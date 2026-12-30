#include "gamefile.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QtEndian>
#include <array>
#include <cstring>
#include <lzma.h>
#include <memory>
#include <vector>
#include <zlib.h>
#include <zstd.h>

namespace gamefile {
namespace {

constexpr qint64 kMaxFile = 16 << 20; // no picture or sound is near this: a larger one is a broken file

quint32 le32(const char *p) { return qFromLittleEndian<quint32>(p); }
quint32 be32(const char *p) { return qFromBigEndian<quint32>(p); }
quint64 be64(const char *p) { return qFromBigEndian<quint64>(p); }
quint64 be48(const char *p) { return quint64(qFromBigEndian<quint16>(p)) << 32 | be32(p + 2); }

QByteArray inflateRaw(const QByteArray &in, qsizetype size)
{
    QByteArray out(size, 0);
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK)
        return {};
    z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    z.avail_in = uInt(in.size());
    z.next_out = reinterpret_cast<Bytef *>(out.data());
    z.avail_out = uInt(size);
    inflate(&z, Z_FINISH);
    const bool ok = z.total_out == uLong(size);
    inflateEnd(&z);
    return ok ? out : QByteArray();
}

// --- a disc image, whatever it is packed in ---

class Image
{
public:
    explicit Image(const QString &path) : f(path) { (void)f.open(QIODevice::ReadOnly); }
    virtual ~Image() = default;
    virtual bool ok() const { return f.isOpen(); }
    // len bytes from off, or nothing
    virtual QByteArray read(qint64 off, qint64 len) { return raw(off, len); }

protected:
    QByteArray raw(qint64 off, qint64 len)
    {
        if (off < 0 || len <= 0 || !f.seek(off))
            return {};
        const QByteArray d = f.read(len);
        return d.size() == len ? d : QByteArray();
    }
    QFile f;
};

// Read in blocks that are packed one by one.
class Blocks : public Image
{
public:
    using Image::Image;
    QByteArray read(qint64 off, qint64 len) override
    {
        QByteArray out;
        if (off < 0 || len <= 0 || blockSize <= 0)
            return out;
        out.reserve(len);
        while (out.size() < len) {
            const qint64 at = off + out.size(), n = at / blockSize;
            if (n != lastBlock) {
                last = block(n);
                lastBlock = n;
            }
            if (last.size() != blockSize) {
                lastBlock = -1;
                return {};
            }
            const qint64 skip = at % blockSize;
            out += last.mid(skip, std::min(blockSize - skip, len - out.size()));
        }
        return out;
    }

protected:
    virtual QByteArray block(qint64 n) = 0;
    qint64 blockSize = 0;

private:
    qint64 lastBlock = -1;
    QByteArray last;
};

class Cso : public Blocks
{
public:
    explicit Cso(const QString &path) : Blocks(path)
    {
        const QByteArray h = raw(0, 24);
        if (!h.startsWith("CISO"))
            return;
        const quint32 size = le32(h.constData() + 16);
        if (size < 512 || size > (1 << 20) || uchar(h[20]) > 1)
            return;
        blockSize = size;
        count = qint64(qFromLittleEndian<quint64>(h.constData() + 8) / size);
        shift = uchar(h[21]) & 31;
    }
    bool ok() const override { return blockSize > 0; }

protected:
    QByteArray block(qint64 n) override
    {
        const QByteArray i = n < count ? raw(24 + n * 4, 8) : QByteArray();
        if (i.isEmpty())
            return {};
        const quint32 a = le32(i.constData()), b = le32(i.constData() + 4);
        const qint64 from = qint64(a & 0x7fffffff) << shift, to = qint64(b & 0x7fffffff) << shift;
        if (a & 0x80000000)
            return raw(from, blockSize);
        return to > from && to - from <= blockSize * 2 ? inflateRaw(raw(from, to - from), blockSize) : QByteArray();
    }

private:
    qint64 count = 0;
    int shift = 0;
};

// --- MAME's CHD, version 5 ---

struct Bits
{
    explicit Bits(const QByteArray &data) : d(data) {}
    quint32 peek(int n)
    {
        while (have < n) {
            buf = buf << 8 | (at < d.size() ? uchar(d[at]) : 0);
            ++at;
            have += 8;
        }
        return n ? quint32(buf >> (have - n) & ((quint64(1) << n) - 1)) : 0;
    }
    void skip(int n) { have -= n; }
    quint32 get(int n)
    {
        const quint32 v = peek(n);
        skip(n);
        return v;
    }
    bool over() const { return at - have / 8 > d.size(); }
    const QByteArray &d;
    quint64 buf = 0;
    qsizetype at = 0;
    int have = 0;
};

// Canonical Huffman codes as MAME makes them: the longest first.
struct Huffman
{
    Huffman(int codes, int longest) : bits(size_t(codes), 0), max(longest) {}
    bool build()
    {
        std::array<quint32, 33> start{};
        for (const int b : bits) {
            if (b > max)
                return false;
            ++start[size_t(b)];
        }
        quint32 next = 0;
        for (int len = 32; len > 0; --len) {
            const quint32 n = (next + start[size_t(len)]) >> 1;
            if (len != 1 && n * 2 != next + start[size_t(len)])
                return false;
            start[size_t(len)] = next;
            next = n;
        }
        table.assign(size_t(1) << max, {0, 0});
        for (size_t c = 0; c < bits.size(); ++c) {
            const int len = bits[c];
            if (!len)
                continue;
            const size_t from = size_t(start[size_t(len)]++) << (max - len), to = from + (size_t(1) << (max - len));
            if (to > table.size())
                return false;
            std::fill(table.begin() + qsizetype(from), table.begin() + qsizetype(to), std::pair<int, int>(int(c), len));
        }
        return true;
    }
    int get(Bits &b) const
    {
        const auto [code, len] = table[b.peek(max)];
        b.skip(len ? len : max);
        return code;
    }
    std::vector<int> bits;
    std::vector<std::pair<int, int>> table;
    int max;
};

class Chd : public Blocks
{
public:
    explicit Chd(const QString &path) : Blocks(path)
    {
        const QByteArray h = raw(0, 124);
        if (!h.startsWith("MComprHD") || be32(h.constData() + 12) != 5)
            return;
        const char *p = h.constData();
        for (int i = 0; i < 4; ++i)
            codecs[size_t(i)] = h.mid(16 + i * 4, 4);
        const quint64 size = be64(p + 32);
        const quint32 hunk = be32(p + 56);
        if (hunk < 512 || hunk > (1 << 20) || be32(p + 60) != 2048 || size > (quint64(1) << 38)) // 2048: a DVD or UMD, not a CD
            return;
        const qint64 hunks = qint64((size + hunk - 1) / hunk);
        blockSize = hunk;
        if (!(codecs[0] == QByteArray(4, 0) ? plainMap(qint64(be64(p + 40)), hunks) : packedMap(qint64(be64(p + 40)), hunks)))
            blockSize = 0;
    }
    bool ok() const override { return blockSize > 0; }

protected:
    QByteArray block(qint64 n) override
    {
        for (int hops = 0; hops < 8; ++hops) { // a hunk can be the same as another
            if (n < 0 || n >= qint64(map.size()))
                return {};
            const Hunk &h = map[size_t(n)];
            if (h.type == Same) {
                n = qint64(h.at);
                continue;
            }
            if (h.type == Plain)
                return h.at ? raw(qint64(h.at), blockSize) : QByteArray(blockSize, 0);
            return h.type < 4 ? unpack(codecs[h.type], raw(qint64(h.at), h.size)) : QByteArray(); // the rest is in a parent file
        }
        return {};
    }

private:
    enum : quint8 { Plain = 4, Same = 5, Parent = 6, RunShort = 7, RunLong = 8, SameAgain = 9, SameNext = 10, ParentSelf = 11, Parent0 = 12, Parent1 = 13 };
    struct Hunk
    {
        quint64 at = 0;
        quint32 size = 0;
        quint8 type = Parent;
    };
    std::vector<Hunk> map;
    std::array<QByteArray, 4> codecs;

    bool plainMap(qint64 at, qint64 hunks)
    {
        const QByteArray m = raw(at, hunks * 4);
        if (m.isEmpty())
            return false;
        map.resize(size_t(hunks));
        for (qint64 i = 0; i < hunks; ++i)
            map[size_t(i)] = {quint64(be32(m.constData() + i * 4)) * quint64(blockSize), quint32(blockSize), Plain};
        return true;
    }

    bool packedMap(qint64 at, qint64 hunks)
    {
        const QByteArray h = raw(at, 16);
        if (h.isEmpty() || be32(h.constData()) > (64 << 20))
            return false;
        const QByteArray m = raw(at + 16, be32(h.constData()));
        const int sizeBits = uchar(h[12]), sameBits = uchar(h[13]), parentBits = uchar(h[14]);
        if (m.isEmpty() || sizeBits > 32 || sameBits > 32 || parentBits > 32)
            return false;
        Bits b(m);
        Huffman types(16, 8);
        for (size_t i = 0; i < 16;) {
            int n = int(b.get(4));
            if (n != 1) {
                types.bits[i++] = n;
            } else if ((n = int(b.get(4))) == 1) {
                types.bits[i++] = n;
            } else {
                for (quint32 run = b.get(4) + 3; run; --run) {
                    if (i >= 16)
                        return false;
                    types.bits[i++] = n;
                }
            }
        }
        if (!types.build())
            return false;
        map.resize(size_t(hunks));
        quint8 last = 0;
        int run = 0;
        for (Hunk &k : map) {
            if (run > 0) {
                k.type = last;
                --run;
                continue;
            }
            const int t = types.get(b);
            if (t == RunShort) {
                run = 2 + types.get(b);
            } else if (t == RunLong) {
                run = 2 + 16 + (types.get(b) << 4);
                run += types.get(b);
            } else {
                last = quint8(t);
            }
            k.type = last;
        }
        quint64 pos = be48(h.constData() + 4), same = 0;
        for (Hunk &k : map) {
            switch (k.type) {
            case 0: case 1: case 2: case 3:
                k.size = b.get(sizeBits);
                k.at = pos;
                pos += k.size;
                b.get(16); // its checksum
                break;
            case Plain:
                k.size = quint32(blockSize);
                k.at = pos;
                pos += k.size;
                b.get(16);
                break;
            case Same:
                k.at = same = b.get(sameBits);
                break;
            case SameNext:
                ++same;
                [[fallthrough]];
            case SameAgain:
                k.type = Same;
                k.at = same;
                break;
            case Parent:
                b.get(parentBits);
                break;
            default:
                k.type = Parent;
            }
        }
        return !b.over();
    }

    QByteArray unpack(const QByteArray &codec, const QByteArray &in) const
    {
        if (in.isEmpty())
            return {};
        if (codec == "zlib")
            return inflateRaw(in, blockSize);
        QByteArray out(blockSize, 0);
        if (codec == "lzma") {
            lzma_options_lzma o{};
            o.dict_size = quint32(std::max<qint64>(blockSize, LZMA_DICT_SIZE_MIN));
            o.lc = 3;
            o.lp = 0;
            o.pb = 2;
            const lzma_filter filters[] = {{LZMA_FILTER_LZMA1, &o}, {LZMA_VLI_UNKNOWN, nullptr}};
            lzma_stream s = LZMA_STREAM_INIT;
            if (lzma_raw_decoder(&s, filters) != LZMA_OK)
                return {};
            s.next_in = reinterpret_cast<const uint8_t *>(in.constData());
            s.avail_in = size_t(in.size());
            s.next_out = reinterpret_cast<uint8_t *>(out.data());
            s.avail_out = size_t(blockSize);
            (void)!lzma_code(&s, LZMA_RUN); // there is no end mark: done when the block is full
            const bool full = s.avail_out == 0;
            lzma_end(&s);
            return full ? out : QByteArray();
        }
        if (codec == "zstd")
            return ZSTD_decompress(out.data(), size_t(blockSize), in.constData(), size_t(in.size())) == size_t(blockSize) ? out : QByteArray();
        if (codec == "huff")
            return unhuff(in, out) ? out : QByteArray();
        return {}; // flac: only ever used for plain sound samples
    }

    static bool unhuff(const QByteArray &in, QByteArray &out)
    {
        Bits b(in);
        Huffman small(24, 6);
        small.bits[0] = int(b.get(3));
        const int first = int(b.get(3)) + 1;
        for (int i = 1, n = 0; i < 24; ++i) {
            if (i >= first && n != 7)
                n = int(b.get(3));
            small.bits[size_t(i)] = i < first || n == 7 ? 0 : n;
        }
        if (!small.build())
            return false;
        Huffman h(256, 16);
        for (size_t i = 0, last = 0; i < 256;) {
            const int v = small.get(b);
            if (v) {
                h.bits[i++] = int(last = size_t(v - 1));
                continue;
            }
            quint32 run = b.get(3) + 2;
            if (run == 9)
                run += b.get(8);
            for (; run && i < 256; --run)
                h.bits[i++] = int(last);
        }
        if (!h.build())
            return false;
        for (char &c : out)
            c = char(h.get(b));
        return !b.over();
    }
};

// --- what is on the disc ---

struct Entry
{
    qint64 at = 0, size = 0;
};

QHash<QByteArray, Entry> list(Image &img, Entry dir)
{
    QHash<QByteArray, Entry> r;
    const QByteArray d = dir.size > 0 && dir.size <= (1 << 20) ? img.read(dir.at, dir.size) : QByteArray();
    for (qsizetype o = 0; o + 34 <= d.size();) {
        const int len = uchar(d[o]);
        if (!len) { // the rest of this sector is empty
            o = (o / 2048 + 1) * 2048;
            continue;
        }
        const int name = uchar(d[o + 32]);
        if (len < 34 || o + len > d.size() || 33 + name > len)
            break;
        r.insert(d.mid(o + 33, name).split(';').first().toUpper(), {qint64(le32(d.constData() + o + 2)) * 2048, le32(d.constData() + o + 10)});
        o += len;
    }
    return r;
}

void keep(Extras &x, const QByteArray &picture, const QByteArray &sound)
{
    if (picture.startsWith("\x89PNG"))
        x.picture = picture;
    if (sound.startsWith("RIFF"))
        x.sound = sound;
}

Extras fromDisc(Image &img)
{
    Extras x;
    const QByteArray volume = img.ok() ? img.read(16 * 2048, 2048) : QByteArray();
    if (volume.mid(1, 5) != "CD001")
        return x;
    const auto root = list(img, {qint64(le32(volume.constData() + 158)) * 2048, le32(volume.constData() + 166)});
    const auto game = list(img, root.value(root.contains("PSP_GAME") ? "PSP_GAME" : "PS3_GAME"));
    const auto get = [&](const char *name) {
        const Entry e = game.value(name);
        return e.size > 0 && e.size <= kMaxFile ? img.read(e.at, e.size) : QByteArray();
    };
    keep(x, get("PIC1.PNG"), get("SND0.AT3"));
    return x;
}

QByteArray whole(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) && f.size() <= kMaxFile ? f.readAll() : QByteArray();
}

} // namespace

bool canHave(const QString &system, const QString &path)
{
    if (system != u"psp" && system != u"ps3" && system != u"psx")
        return false;
    const QString e = QFileInfo(path).suffix().toLower();
    if (system == u"psx")
        return e == u"pbp";
    return e == u"iso" || e == u"cso" || e == u"chd" || e == u"pbp" || system == u"ps3";
}

Extras read(const QString &path)
{
    Extras x;
    if (QFileInfo(path).isDir()) { // a PS3 game's folder: a disc's, or an installed one's
        for (const char *sub : {"/PS3_GAME", ""}) {
            const QString d = path + QLatin1String(sub);
            keep(x, whole(d + QStringLiteral("/PIC1.PNG")), whole(d + QStringLiteral("/SND0.AT3")));
            if (!x.picture.isEmpty() || !x.sound.isEmpty())
                break;
        }
        return x;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return x;
    const QByteArray h = f.read(40);
    if (h.startsWith(QByteArray("\0PBP", 4)) && h.size() == 40) { // offsets of eight files, one after the other
        const auto part = [&](int n) {
            const qint64 a = le32(h.constData() + 8 + n * 4), b = le32(h.constData() + 12 + n * 4);
            return b > a && b - a <= kMaxFile && f.seek(a) ? f.read(b - a) : QByteArray();
        };
        keep(x, part(4), part(5));
        return x;
    }
    f.close();
    std::unique_ptr<Image> img;
    if (h.startsWith("MComprHD"))
        img = std::make_unique<Chd>(path);
    else if (h.startsWith("CISO"))
        img = std::make_unique<Cso>(path);
    else
        img = std::make_unique<Image>(path);
    return fromDisc(*img);
}

} // namespace gamefile
