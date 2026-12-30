#include "makers.h"

#include <QHash>
#include <QStringList>

Maker makerOf(const QString &system)
{
    static const QHash<QString, Maker> all = [] {
        QHash<QString, Maker> h;
        const auto add = [&h](const char *maker, const char *systems) {
            for (const QString &s : QString::fromLatin1(systems).split(u' '))
                h.insert(s.section(u':', 0, 0), {QString::fromLatin1(maker), s.section(u':', 1).toInt()});
        };
        add("Acorn", "bbcmicro:1981 electron:1983 archimedes:1987");
        add("Amstrad", "amstradcpc:1984 gx4000:1990");
        add("Apple", "apple2:1977 macintosh:1984 apple2gs:1986");
        add("Arcade", "arcade:0 mame:0 mame-advmame:0 fbneo:0 fba:0 laserdisc:1983 consolearcade:1984 daphne:1983 "
                      "hypseus:1983 pcarcade:2003 type-x:2004 atomiswave:2003 triforce:2002 namco2x6:2001");
        add("Atari", "atari2600:1977 atari800:1979 atari5200:1982 atarist:1985 atari7800:1986 atarixe:1987 "
                     "atarilynx:1989 atarijaguar:1993 atarijaguarcd:1995");
        add("Bandai", "sufami:1996 wonderswan:1999 wonderswancolor:2000");
        add("Capcom", "cps:1988 cps1:1988 cps2:1993 cps3:1996");
        add("Coleco", "colecovision:1982 adam:1983");
        add("Commodore", "vic20:1980 c64:1982 c16:1984 plus4:1984 amiga:1985 cdtv:1991 amiga600:1992 amiga1200:1992 amigacd32:1993");
        add("Fujitsu", "fm7:1982 fmtowns:1989");
        add("Magnavox", "odyssey2:1978");
        add("Mattel", "intellivision:1979");
        add("Microsoft", "dos:1981 msx:1983 msx1:1983 msx2:1985 windows:1985 windows3x:1990 msxturbor:1991 windows9x:1995 "
                         "xbox:2001 xbox360:2005 xboxone:2013");
        add("NEC", "pc88:1981 pc98:1982 pcengine:1987 pcenginecd:1988 tg16:1989 tg-cd:1989 supergrafx:1989 pcfx:1994");
        add("Nintendo", "gameandwatch:1980 famicom:1983 nes:1985 fds:1986 gb:1989 sfc:1990 snesna:1991 snes:1992 sgb:1994 "
                        "satellaview:1995 virtualboy:1995 n64:1996 gbc:1998 n64dd:1999 gba:2001 gc:2001 pokemini:2001 "
                        "nds:2004 wii:2006 n3ds:2011 wiiu:2012 switch:2017");
        add("Panasonic", "3do:1993");
        add("Philips", "videopac:1978 cdimono1:1991");
        add("Sega", "sg-1000:1983 mark3:1985 mastersystem:1986 megadrivejp:1988 genesis:1989 megadrive:1990 gamegear:1990 "
                    "megacdjp:1991 segacd:1992 megacd:1993 model2:1993 saturnjp:1994 sega32x:1994 sega32xjp:1994 "
                    "sega32xna:1994 stv:1994 saturn:1995 model3:1996 dreamcast:1998 naomi:1998 naomigd:1998 naomi2:2000");
        add("Sharp", "x1:1982 x68000:1987");
        add("Sinclair", "zx81:1981 zxspectrum:1982 zxnext:2017");
        add("SNK", "neogeo:1990 neogeocd:1994 neogeocdjp:1994 ngp:1998 ngpc:1999");
        add("Sony", "psx:1994 ps2:2000 psp:2004 ps3:2006 psvita:2011 ps4:2013");
        add("Tandy", "trs-80:1977 coco:1980");
        add("Thomson", "moto:1984 to8:1986");
        add("VTech", "crvision:1982 vsmile:2004");
        // the only one of its maker
        add("Bally", "astrocde:1978");
        add("Bit Corporation", "gamate:1990");
        add("Casio", "pv1000:1983");
        add("Creatronic", "megaduck:1993");
        add("Emerson", "arcadia:1982");
        add("Epoch", "scv:1984");
        add("Fairchild", "channelf:1976");
        add("Funtech", "supracan:1995");
        add("GCE", "vectrex:1982");
        add("Google", "android:2008");
        add("Hartung", "gmaster:1990");
        add("IBM", "pc:1981");
        add("Nokia", "ngage:2003");
        add("Tiger", "gamecom:1997");
        add("Watara", "supervision:1992");
        return h;
    }();
    return all.value(system.toLower());
}
