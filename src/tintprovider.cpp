#include "tintprovider.h"

#include <QColor>
#include <QBuffer>
#include <QImageReader>
#include <QUrl>

QImage TintProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const qsizetype slash = id.indexOf(u'/');
    const QColor tint(QUrl::fromPercentEncoding(id.left(slash).toUtf8()));
    const QUrl url(QUrl::fromPercentEncoding(id.mid(slash + 1).toUtf8()));
    QBuffer data;
    QImageReader r;
    if (url.scheme() == u"data") { // data:image/svg+xml;base64,... (built-in icons)
        const QString s = url.toString();
        data.setData(QByteArray::fromBase64(s.mid(s.indexOf(u',') + 1).toLatin1()));
        data.open(QIODevice::ReadOnly);
        r.setDevice(&data);
    } else {
        r.setFileName(url.isLocalFile() ? url.toLocalFile() : url.scheme() == u"qrc" ? u':' + url.path() : url.toString());
    }
    r.setAutoTransform(true);
    const QSize native = r.size();
    if (requestedSize.isValid() && native.isValid()) {
        // fit within the requested size, keeping the aspect ratio (as Image.sourceSize does)
        QSize s = native.scaled(requestedSize.width() > 0 ? requestedSize.width() : native.width() * requestedSize.height() / std::max(1, native.height()),
                                requestedSize.height() > 0 ? requestedSize.height() : native.height() * requestedSize.width() / std::max(1, native.width()),
                                Qt::KeepAspectRatio);
        r.setScaledSize(s.expandedTo(QSize(1, 1)));
    }
    QImage img = r.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (!img.isNull() && tint.isValid() && tint != QColor(Qt::white)) {
        const float tr = tint.redF(), tg = tint.greenF(), tb = tint.blueF(), ta = tint.alphaF();
        for (int y = 0; y < img.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const QRgb p = line[x];
                line[x] = qRgba(int(qRed(p) * tr * ta), int(qGreen(p) * tg * ta), int(qBlue(p) * tb * ta), int(qAlpha(p) * ta));
            }
        }
    }
    if (size)
        *size = img.size();
    return img;
}
