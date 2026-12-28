#include "text/languagecodes.h"

#include "text/dictionaries.h"

#include <QHash>
#include <QStringList>

namespace jp::dict {
namespace {

// By tag. Where a tag has more than one number, the first is the one written.
const struct {
    const char *tag;
    quint32 code;
} kCodes[] = {
    {"af-ZA", 0x0436}, {"am-ET", 0x045E}, {"ar-AE", 0x3801}, {"ar-BH", 0x3C01}, {"ar-DZ", 0x1401}, {"ar-EG", 0x0C01}, {"ar-IQ", 0x0801}, {"ar-JO", 0x2C01}, {"ar-KW", 0x3401},
    {"ar-LB", 0x3001}, {"ar-LY", 0x1001}, {"ar-MA", 0x1801}, {"ar-OM", 0x2001}, {"ar-QA", 0x4001}, {"ar-SA", 0x0401}, {"ar-SY", 0x2801}, {"ar-TN", 0x1C01}, {"ar-YE", 0x2401},
    {"arn-CL", 0x047A}, {"as-IN", 0x044D}, {"az-AZ", 0x042C}, {"az-AZ", 0x082C}, {"ba-RU", 0x046D}, {"be-BY", 0x0423}, {"bg-BG", 0x0402}, {"bn-BD", 0x0845},
    {"bn-IN", 0x0445}, {"bo-CN", 0x0451}, {"br-FR", 0x047E}, {"bs-BA", 0x141A}, {"bs-BA", 0x201A}, {"ca-ES", 0x0403}, {"chr-US", 0x045C}, {"ckb-IQ", 0x0492},
    {"co-FR", 0x0483}, {"cs-CZ", 0x0405}, {"cy-GB", 0x0452}, {"da-DK", 0x0406}, {"de-AT", 0x0C07}, {"de-CH", 0x0807}, {"de-DE", 0x0407}, {"de-LI", 0x1407}, {"de-LU", 0x1007},
    {"dsb-DE", 0x082E}, {"dv-MV", 0x0465}, {"dz-BT", 0x0C51}, {"el-GR", 0x0408}, {"en-AU", 0x0C09}, {"en-BZ", 0x2809}, {"en-CA", 0x1009}, {"en-GB", 0x0809},
    {"en-HK", 0x3C09}, {"en-ID", 0x3809}, {"en-IE", 0x1809}, {"en-IN", 0x4009}, {"en-JM", 0x2009}, {"en-MY", 0x4409}, {"en-NZ", 0x1409}, {"en-PH", 0x3409}, {"en-SG", 0x4809},
    {"en-TT", 0x2C09}, {"en-US", 0x0409}, {"en-ZA", 0x1C09}, {"en-ZW", 0x3009}, {"es-AR", 0x2C0A}, {"es-BO", 0x400A}, {"es-CL", 0x340A}, {"es-CO", 0x240A}, {"es-CR", 0x140A},
    {"es-CU", 0x5C0A}, {"es-DO", 0x1C0A}, {"es-EC", 0x300A}, {"es-ES", 0x0C0A}, {"es-ES", 0x040A}, {"es-GT", 0x100A}, {"es-HN", 0x480A}, {"es-MX", 0x080A}, {"es-NI", 0x4C0A},
    {"es-PA", 0x180A}, {"es-PE", 0x280A}, {"es-PR", 0x500A}, {"es-PY", 0x3C0A}, {"es-SV", 0x440A}, {"es-US", 0x540A}, {"es-UY", 0x380A}, {"es-VE", 0x200A}, {"et-EE", 0x0425},
    {"eu-ES", 0x042D}, {"fa-AF", 0x048C}, {"fa-IR", 0x0429}, {"ff-SN", 0x0867}, {"fi-FI", 0x040B}, {"fil-PH", 0x0464}, {"fo-FO", 0x0438}, {"fr-BE", 0x080C},
    {"fr-CA", 0x0C0C}, {"fr-CD", 0x240C}, {"fr-CH", 0x100C}, {"fr-CI", 0x300C}, {"fr-CM", 0x2C0C}, {"fr-FR", 0x040C}, {"fr-HT", 0x3C0C}, {"fr-LU", 0x140C}, {"fr-MA", 0x380C},
    {"fr-MC", 0x180C}, {"fr-ML", 0x340C}, {"fr-RE", 0x200C}, {"fr-SN", 0x280C}, {"fy-NL", 0x0462}, {"ga-IE", 0x083C}, {"gd-GB", 0x0491}, {"gl-ES", 0x0456}, {"gn-PY", 0x0474},
    {"gsw-FR", 0x0484}, {"gu-IN", 0x0447}, {"ha-NG", 0x0468}, {"haw-US", 0x0475}, {"he-IL", 0x040D}, {"hi-IN", 0x0439}, {"hr-BA", 0x101A}, {"hr-HR", 0x041A},
    {"hsb-DE", 0x042E}, {"hu-HU", 0x040E}, {"hy-AM", 0x042B}, {"id-ID", 0x0421}, {"ig-NG", 0x0470}, {"ii-CN", 0x0478}, {"is-IS", 0x040F}, {"it-CH", 0x0810},
    {"it-IT", 0x0410}, {"iu-CA", 0x045D}, {"iu-CA", 0x085D}, {"ja-JP", 0x0411}, {"ka-GE", 0x0437}, {"kk-KZ", 0x043F}, {"kl-GL", 0x046F}, {"km-KH", 0x0453}, {"kn-IN", 0x044B},
    {"ko-KR", 0x0412}, {"kok-IN", 0x0457}, {"ks-IN", 0x0860}, {"ky-KG", 0x0440}, {"la-VA", 0x0476}, {"lb-LU", 0x046E}, {"lo-LA", 0x0454}, {"lt-LT", 0x0427},
    {"lv-LV", 0x0426}, {"mi-NZ", 0x0481}, {"mk-MK", 0x042F}, {"ml-IN", 0x044C}, {"mn-CN", 0x0850}, {"mn-MN", 0x0450}, {"mni-IN", 0x0458}, {"moh-CA", 0x047C},
    {"mr-IN", 0x044E}, {"ms-BN", 0x083E}, {"ms-MY", 0x043E}, {"mt-MT", 0x043A}, {"my-MM", 0x0455}, {"nb-NO", 0x0414}, {"ne-IN", 0x0861}, {"ne-NP", 0x0461}, {"nl-BE", 0x0813},
    {"nl-NL", 0x0413}, {"nn-NO", 0x0814}, {"nso-ZA", 0x046C}, {"oc-FR", 0x0482}, {"om-ET", 0x0472}, {"or-IN", 0x0448}, {"pa-IN", 0x0446}, {"pa-PK", 0x0846},
    {"pl-PL", 0x0415}, {"ps-AF", 0x0463}, {"pt-BR", 0x0416}, {"pt-PT", 0x0816}, {"qu-BO", 0x046B}, {"qu-EC", 0x086B}, {"qu-PE", 0x0C6B}, {"quc-GT", 0x0486},
    {"rm-CH", 0x0417}, {"ro-MD", 0x0818}, {"ro-RO", 0x0418}, {"ru-MD", 0x0819}, {"ru-RU", 0x0419}, {"rw-RW", 0x0487}, {"sa-IN", 0x044F}, {"sah-RU", 0x0485},
    {"sd-IN", 0x0459}, {"sd-PK", 0x0859}, {"se-FI", 0x0C3B}, {"se-NO", 0x043B}, {"se-SE", 0x083B}, {"si-LK", 0x045B}, {"sk-SK", 0x041B}, {"sl-SI", 0x0424},
    {"sma-NO", 0x183B}, {"sma-SE", 0x1C3B}, {"smj-NO", 0x103B}, {"smj-SE", 0x143B}, {"smn-FI", 0x243B}, {"sms-FI", 0x203B}, {"so-SO", 0x0477}, {"sq-AL", 0x041C},
    {"sr-BA", 0x1C1A}, {"sr-BA", 0x181A}, {"sr-ME", 0x301A}, {"sr-ME", 0x2C1A}, {"sr-RS", 0x281A}, {"sr-RS", 0x081A}, {"sr-RS", 0x0C1A}, {"sr-RS", 0x241A}, {"st-ZA", 0x0430},
    {"sv-FI", 0x081D}, {"sv-SE", 0x041D}, {"sw-KE", 0x0441}, {"syr-SY", 0x045A}, {"ta-IN", 0x0449}, {"ta-LK", 0x0849}, {"te-IN", 0x044A}, {"tg-TJ", 0x0428},
    {"th-TH", 0x041E}, {"ti-ER", 0x0873}, {"ti-ET", 0x0473}, {"tk-TM", 0x0442}, {"tn-BW", 0x0832}, {"tn-ZA", 0x0432}, {"tr-TR", 0x041F}, {"ts-ZA", 0x0431}, {"tt-RU", 0x0444},
    {"tzm-DZ", 0x085F}, {"ug-CN", 0x0480}, {"uk-UA", 0x0422}, {"ur-IN", 0x0820}, {"ur-PK", 0x0420}, {"uz-UZ", 0x0443}, {"uz-UZ", 0x0843}, {"ve-ZA", 0x0433},
    {"vi-VN", 0x042A}, {"wo-SN", 0x0488}, {"xh-ZA", 0x0434}, {"yo-NG", 0x046A}, {"zh-CN", 0x0804}, {"zh-HK", 0x0C04}, {"zh-MO", 0x1404}, {"zh-SG", 0x1004}, {"zh-TW", 0x0404},
    {"zu-ZA", 0x0435}
};

const QHash<QString, quint32> &codes()
{
    static const QHash<QString, quint32> byTag = [] {
        QHash<QString, quint32> h;
        for (const auto &e : kCodes)
            if (!h.contains(QLatin1String(e.tag))) h.insert(QLatin1String(e.tag), e.code);
        return h;
    }();
    return byTag;
}

} // namespace

quint32 languageCode(const QString &tag)
{
    if (tag.trimmed().isEmpty()) return codes().value(QStringLiteral("en-US"));
    if (const quint32 code = codes().value(tag)) return code;   // (a save asks for every run)
    const QString language = QString(tag).replace(QLatin1Char('_'), QLatin1Char('-')).section(QLatin1Char('-'), 0, 0, QString::SectionSkipEmpty).toLower();
    for (const QString &t : {listedTag(tag), match(tag), listedTag(language)})
        if (const quint32 code = t.isEmpty() ? 0 : codes().value(t)) return code;
    for (const auto &e : kCodes)
        if (QLatin1String(e.tag).startsWith(language + QLatin1Char('-'))) return e.code;
    return 0;
}

QString languageOfCode(quint32 code)
{
    static const QHash<quint32, QString> byCode = [] {
        QHash<quint32, QString> h;
        for (const auto &e : kCodes) h.insert(e.code, QLatin1String(e.tag));
        return h;
    }();
    return byCode.value(code);
}

} // namespace jp::dict
