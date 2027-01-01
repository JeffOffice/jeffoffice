// JeffDeck's tests of open document presentations: reading, writing, and saving from the window.
#include <QScopeGuard>
#include "office/xml.h"
#include "core/fonts.h"
#include "deckhelpers.h"
#include "../localepin.h"
#include "text/storyio.h"
#include "../office/odfvalidate.h"
#include "office/packageprops.h"
#include "app/lossywarning.h"
#include "office/hyperlink.h"
#include "core/version.h"
#include "core/notesmaster.h"
#include "io/heldsave.h"
#include "ole/odfobject.h"
#include <QJsonObject>
#include "office/mathobject.h"
#include "wml/wmlmathedit.h"
#include "wml/wmlmathpath.h"
#include "text/textengine.h"

namespace odptest {

// A chart object as the other office suite writes one: its numbers in a table of their own, and the picture it keeps of itself in its own metafile format.
QByteArray sampleChart()
{
    return (QStringLiteral("<?xml version=\"1.0\"?><office:document-content") + kNs + QStringLiteral("><office:automatic-styles>"
        "<style:style style:name=\"ch1\" style:family=\"chart\"><style:chart-properties chart:stacked=\"false\"/></style:style>"
        "<style:style style:name=\"ch2\" style:family=\"chart\"><style:graphic-properties draw:fill-color=\"#4f81bd\"/></style:style></office:automatic-styles>"
        "<office:body><office:chart><chart:chart chart:class=\"chart:bar\" svg:width=\"8cm\" svg:height=\"5cm\"><chart:title><text:p>Sales by quarter</text:p></chart:title>"
        "<chart:legend chart:legend-position=\"end\"/><chart:plot-area chart:style-name=\"ch1\"><chart:axis chart:dimension=\"x\" chart:name=\"primary-x\">"
        "<chart:categories table:cell-range-address=\"local-table.$A$2:.$A$4\"/></chart:axis><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"><chart:grid chart:class=\"major\"/></chart:axis>"
        "<chart:series chart:values-cell-range-address=\"local-table.$B$2:.$B$4\" chart:label-cell-address=\"local-table.$B$1\" chart:style-name=\"ch2\" chart:class=\"chart:bar\"/></chart:plot-area>"
        "<table:table table:name=\"local-table\"><table:table-header-columns><table:table-column/></table:table-header-columns><table:table-columns><table:table-column/></table:table-columns>"
        "<table:table-header-rows><table:table-row><table:table-cell/><table:table-cell office:value-type=\"string\"><text:p>Revenue</text:p></table:table-cell></table:table-row></table:table-header-rows>"
        "<table:table-rows><table:table-row><table:table-cell office:value-type=\"string\"><text:p>Q1</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"10\"/></table:table-row>"
        "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>Q2</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"20\"/></table:table-row>"
        "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>Q3</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"15\"/></table:table-row>"
        "</table:table-rows></table:table></chart:chart></office:chart></office:body></office:document-content>")).toUtf8();
}

// A chart object's content with a table of its own: the first column names the categories, each other column is a series (named S1, S2...),
// drawn as `cls`. `autoStyles` are the styles it uses, `plotXml` goes in the plot area before the series, `seriesXml` inside each series, and
// `categories` is the range the x axis names, or empty for the column of names itself.
QByteArray chartContent(const QString &cls, const QStringList &names, const QVector<QVector<double>> &columns, const QString &autoStyles = QString(), const QString &plotXml = QString(),
                        const QString &seriesAttrs = QString(), const QString &seriesXml = QString(), const QString &categories = QString(), const QString &axesXml = QString())
{
    const int n = int(names.size());
    QString header = QStringLiteral("<table:table-row><table:table-cell/>"), body;
    for (int c = 0; c < columns.size(); ++c) header += QStringLiteral("<table:table-cell office:value-type=\"string\"><text:p>S%1</text:p></table:table-cell>").arg(c + 1);
    header += QStringLiteral("</table:table-row>");
    for (int r = 0; r < n; ++r) {
        body += QStringLiteral("<table:table-row><table:table-cell office:value-type=\"string\"><text:p>%1</text:p></table:table-cell>").arg(names[r]);
        for (const QVector<double> &column : columns)
            body += QStringLiteral("<table:table-cell office:value-type=\"float\" office:value=\"%1\"><text:p>%1</text:p></table:table-cell>").arg(r < column.size() ? column[r] : 0);
        body += QStringLiteral("</table:table-row>");
    }
    QString series;
    for (int c = 0; c < columns.size(); ++c) {
        const QChar col = QChar('B' + c);
        series += QStringLiteral("<chart:series chart:values-cell-range-address=\"local-table.$%1$2:.$%1$%2\" chart:label-cell-address=\"local-table.$%1$1\" chart:class=\"%3\" %4>%5</chart:series>")
                      .arg(col).arg(n + 1).arg(cls, seriesAttrs, seriesXml);
    }
    const QString axes = axesXml.isEmpty() ? QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"><chart:categories table:cell-range-address=\"%1\"/></chart:axis>"
                                                           "<chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"><chart:grid chart:class=\"major\"/></chart:axis>")
                                                 .arg(categories.isEmpty() ? QStringLiteral("local-table.$A$2:.$A$%1").arg(n + 1) : categories)
                                           : axesXml;
    return (QStringLiteral("<?xml version=\"1.0\"?><office:document-content") + kNs + QStringLiteral("><office:automatic-styles>") + autoStyles
            + QStringLiteral("</office:automatic-styles><office:body><office:chart><chart:chart chart:class=\"%1\"><chart:legend chart:legend-position=\"end\"/><chart:plot-area>").arg(cls)
            + plotXml + axes + series + QStringLiteral("</chart:plot-area><table:table table:name=\"local-table\"><table:table-header-rows>") + header
            + QStringLiteral("</table:table-header-rows><table:table-rows>") + body + QStringLiteral("</table:table-rows></table:table></chart:chart></office:chart></office:body></office:document-content>"))
        .toUtf8();
}

// A presentation of one slide with a frame for each of `sizes` (width and height in points), every one holding the chart `chart` (as another part
// of the file, with a picture of its own that can't be shown).
QByteArray chartDeck(const QByteArray &chart, const QVector<QSizeF> &sizes)
{
    QString frames;
    for (const QSizeF &s : sizes)
        frames += QStringLiteral("<draw:frame draw:style-name=\"gr5\" draw:layer=\"layout\" svg:width=\"%1pt\" svg:height=\"%2pt\" svg:x=\"1cm\" svg:y=\"1cm\"><draw:object xlink:href=\"./Object 1\"/>"
                                 "<draw:image xlink:href=\"./ObjectReplacements/Object 1\"/></draw:frame>").arg(s.width()).arg(s.height());
    return odpZip(odpContent(sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + frames + QStringLiteral("</draw:page>")),
                  odpStyles(), {{QStringLiteral("Object 1/content.xml"), chart}, {QStringLiteral("ObjectReplacements/Object 1"), QByteArray("VCLMTF\1\0 a metafile of the producer's own")}});
}

QByteArray sampleOdp()
{
    return odpZip(sampleContent(), odpStyles(), {{QStringLiteral("Pictures/a.png"), png(200, 100, QColor(200, 30, 30))},
                                                 {QStringLiteral("ObjectReplacements/Object 1"), png(40, 30, QColor(30, 30, 200))},
                                                 {QStringLiteral("Object 2/content.xml"), sampleChart()},
                                                 {QStringLiteral("ObjectReplacements/Object 2"), QByteArray("VCLMTF\1\0 a metafile of the producer's own")}});
}

// What one object of a slide is, as the model keeps it: enough to tell that a presentation written and read again has the same slides.
QString describeItem(const Document &d, const Item &it)
{
    QStringList s;
    s << itemTypeName(it.type()) << QStringLiteral("%1,%2 %3x%4").arg(it.rect.x(), 0, 'f', 1).arg(it.rect.y(), 0, 'f', 1).arg(it.rect.width(), 0, 'f', 1).arg(it.rect.height(), 0, 'f', 1);
    s << QStringLiteral("rot %1").arg(std::lround(it.rotation));
    if (it.flipH || it.flipV) s << QStringLiteral("flip %1%2").arg(it.flipH).arg(it.flipV);
    s << (it.role.isEmpty() ? QString() : it.role.section(QLatin1Char(':'), 0, 1));
    if (it.type() != ItemType::Line && it.type() != ItemType::Table && it.type() != ItemType::Group) {
        s << QStringLiteral("fill %1").arg(it.fill.type == Fill::Solid ? it.fill.color.toString() + QStringLiteral("/") + QString::number(it.fill.transparency, 'f', 2) : QString::number(int(it.fill.type)));
    }
    if (!it.stroke.isNone()) s << QStringLiteral("line %1 %2 %3 %4 %5").arg(it.stroke.width, 0, 'f', 2).arg(it.stroke.color.toString()).arg(int(it.stroke.dash)).arg(int(it.stroke.startArrow)).arg(int(it.stroke.endArrow));
    if (it.fx.shadow.on) s << QStringLiteral("shadow");
    if (it.type() == ItemType::Text) {
        const auto &t = static_cast<const TextItem &>(it);
        s << d.storyDoc(t.storyId)->toPlainText() << QStringLiteral("valign %1 autofit %2").arg(int(t.valign)).arg(int(t.autofit));
    } else if (it.type() == ItemType::Shape) {
        const auto &sh = static_cast<const ShapeItem &>(it);
        s << sh.shape << (sh.storyId.isEmpty() ? QString() : d.storyDoc(sh.storyId)->toPlainText());
    } else if (it.type() == ItemType::Picture) {
        const auto &p = static_cast<const PictureItem &>(it);
        s << QStringLiteral("image %1").arg(p.imageId.isEmpty() ? 0 : qHash(d.images.value(p.imageId).bytes)) << QStringLiteral("crop %1,%2 %3x%4").arg(p.imgRect.x(), 0, 'f', 1).arg(p.imgRect.y(), 0, 'f', 1).arg(p.imgRect.width(), 0, 'f', 1).arg(p.imgRect.height(), 0, 'f', 1);
    } else if (it.type() == ItemType::Line) {
        const auto &l = static_cast<const LineItem &>(it);
        s << QStringLiteral("%1,%2 to %3,%4 route %5").arg(l.p1.x(), 0, 'f', 1).arg(l.p1.y(), 0, 'f', 1).arg(l.p2.x(), 0, 'f', 1).arg(l.p2.y(), 0, 'f', 1).arg(int(l.route));
    } else if (it.type() == ItemType::Table) {
        const auto &t = static_cast<const TableItem &>(it);
        s << QStringLiteral("%1x%2").arg(t.rows).arg(t.cols);
        for (int r = 0; r < t.rows; ++r)
            for (int c = 0; c < t.cols; ++c) {
                const TableCell &cell = t.cell(r, c);
                s << QStringLiteral("[%1 %2 %3 %4 %5]").arg(cell.covered).arg(cell.rowSpan).arg(cell.colSpan).arg(d.storyDoc(cell.storyId)->toPlainText(), cell.fill.type == Fill::Solid ? cell.fill.color.toString() : QString());
            }
    } else if (it.type() == ItemType::Group) {
        s << QStringLiteral("%1 children").arg(static_cast<const GroupItem &>(it).children.size());
    }
    return s.join(QLatin1Char('|'));
}

// The first difference between two presentations that should be alike (empty when there is none).
QString odpDifference(const Document &a, const Document &b)
{
    if (a.pages.size() != b.pages.size()) return QStringLiteral("slides %1 and %2").arg(a.pages.size()).arg(b.pages.size());
    if (a.pageSize() != b.pageSize()) return QStringLiteral("slide size");
    for (int i = 0; i < a.pages.size(); ++i) {
        const Page &x = *a.pages[i], &y = *b.pages[i];
        const QString at = QStringLiteral("slide %1: ").arg(i + 1);
        if (x.hidden != y.hidden) return at + QStringLiteral("hidden");
        if (x.showMasterItems != y.showMasterItems) return at + QStringLiteral("master items");
        if (x.title != y.title) return at + QStringLiteral("title \"%1\" and \"%2\"").arg(x.title, y.title);
        if (!(deck::transitionOf(x) == deck::transitionOf(y))) return at + QStringLiteral("transition");
        if (deck::notesText(a, x) != deck::notesText(b, y)) return at + QStringLiteral("notes");
        if (x.background.toJson() != y.background.toJson()) return at + QStringLiteral("background");
        QStringList da, db;
        walkItems(x.items, [&](const ItemPtr &it) { da << describeItem(a, *it); });
        walkItems(y.items, [&](const ItemPtr &it) { db << describeItem(b, *it); });
        if (da.size() != db.size()) return at + QStringLiteral("%1 objects and %2:\n%3\n%4").arg(da.size()).arg(db.size()).arg(da.join(QLatin1Char('\n')), db.join(QLatin1Char('\n')));
        for (int k = 0; k < da.size(); ++k)
            if (da[k] != db[k]) return at + QStringLiteral("object %1:\n%2\n%3").arg(k + 1).arg(da[k], db[k]);
    }
    return QString();
}

// An attribute of an element by the name it has there ("draw:name").
QString attrOf(const QDomElement &e, const char *qualified)
{
    static const QHash<QString, QString> spaces = {
        {QStringLiteral("draw"), QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:drawing:1.0")}, {QStringLiteral("text"), QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:text:1.0")},
        {QStringLiteral("presentation"), QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:presentation:1.0")}, {QStringLiteral("smil"), QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:smil-compatible:1.0")},
        {QStringLiteral("office"), QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:office:1.0")}};
    const QString q = QString::fromLatin1(qualified);
    return e.attributeNS(spaces.value(q.section(QLatin1Char(':'), 0, 0)), q.section(QLatin1Char(':'), 1));
}

} // namespace odptest

namespace {

// What a save and a reopen keep, through the app's own path (saveAnyPresentationFile, importAnyPresentationFile), in both formats: the comments with
// their replies, the effects with their timings, the custom shows, and how the show plays. Then an edit of each, a second save, and a second reopen.
std::unique_ptr<Document> readBackDeck()
{
    auto d = deck::newPresentation();
    deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
    deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
    Page &slide = *d->pages[1];
    QVector<int> nums;
    for (int i = 0; i < 4; ++i) {
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(20 + 80 * i, 300, 60, 40);
        s->fill = Fill::solid(ColorRef::rgb(Qt::red));
        slide.items.push_back(s);
        nums << deck::shapeNumber(slide, s->id);
    }
    deck::AnimSequence seq;
    int n = 0;
    for (const char *id : {"entr.appear", "entr.fade", "entr.fly", "entr.wipe", "emph.spin", "emph.transparency", "emph.growshrink", "exit.fade", "exit.disappear"}) {
        deck::Anim a = deck::makeAnim(QString::fromLatin1(id), nums[n % 4]);
        if (a.kind.isEmpty()) continue;
        a.start = n == 0 ? deck::EffectStart::OnClick : n % 3 == 0 ? deck::EffectStart::OnClick : n % 3 == 1 ? deck::EffectStart::WithPrevious : deck::EffectStart::AfterPrevious;
        if (a.duration > 0) a.duration = 900 + 100 * n;
        a.delay = n * 100;
        if (n == 3) a.rewind = true;
        if (id == QByteArray("emph.spin")) a.amount = 180, a.variant = QStringLiteral("ccw");
        if (id == QByteArray("emph.transparency")) a.amount = 70;
        if (id == QByteArray("emph.growshrink")) a.amount = 200;
        seq.add(a);
        ++n;
    }
    deck::setAnimations(*d, slide, seq);
    comments::CommentAuthor pat{QStringLiteral("Pat Doe"), QStringLiteral("PD")}, lee{QStringLiteral("Sam Lee"), QStringLiteral("SL")};
    const QDateTime noon(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::utc());
    const QString first = comments::addComment(slide, pat, QStringLiteral("Check\nthe numbers & <more>"), QPointF(100, 40), noon);
    comments::addReply(slide, first, lee, QStringLiteral("Done"), noon.addSecs(3600));
    comments::addReply(slide, first, pat, QStringLiteral("Thanks"), noon.addSecs(7200));
    comments::addComment(slide, lee, QStringLiteral("Second at the same place"), QPointF(100, 40), noon.addDays(1));
    comments::addComment(*d->pages[0], lee, QStringLiteral("On the first"), QPointF(300, 200), noon.addDays(2));
    QVector<deck::CustomShow> shows;
    shows.append({0, QStringLiteral("Short, with a comma"), {d->pages[2]->id, d->pages[0]->id, d->pages[2]->id}});
    shows.append({1, QStringLiteral("Second"), {d->pages[1]->id}});
    deck::setCustomShows(*d, shows);
    deck::ShowSettings st;
    st.type = deck::ShowSettings::Type::Individual;
    st.loop = true;
    st.animation = false;
    st.useTimings = false;
    st.slides = deck::ShowSettings::Slides::Custom;
    st.customShow = 1;
    deck::setShowSettings(*d, st);
    return d;
}

// The things a reopened presentation is checked by, as text: slide by slide the comments and the effects (by the place of the shape each aims at),
// then the custom shows by the places of their slides, and what the show settings come to.
QStringList readBackModel(const Document &d)
{
    QStringList m;
    for (int i = 0; i < d.pages.size(); ++i) {
        for (const comments::Comment &c : comments::commentsOf(*d.pages[i])) {
            m << QStringLiteral("comment %1|%2|%3|%4|%5|%6,%7").arg(i).arg(c.author, c.initials, c.date.toString(Qt::ISODate), c.text).arg(c.at.x(), 0, 'f', 1).arg(c.at.y(), 0, 'f', 1);
            for (const comments::CommentReply &r : c.replies) m << QStringLiteral("  reply|%1|%2|%3|%4").arg(r.author, r.initials, r.date.toString(Qt::ISODate), r.text);
        }
        const deck::AnimSequence seq = deck::readAnimations(*d.pages[i], &d);
        for (const deck::Anim &a : seq.effects) {
            int at = -1;
            for (int k = 0; k < d.pages[i]->items.size(); ++k)
                if (d.pages[i]->items[k]->sourceId == a.shape) at = k;
            m << QStringLiteral("effect %1|%2|%3|%4|start %5|%6 ms|delay %7|rewind %8|amount %9|repeat %10|shape %11")
                     .arg(i).arg(a.kind, a.variant).arg(int(a.cls)).arg(int(a.start)).arg(a.duration).arg(a.delay).arg(a.rewind).arg(a.amount).arg(a.repeat).arg(at);
        }
    }
    const QHash<QString, int> places = deck::pageIndexById(d);
    for (const deck::CustomShow &s : deck::customShowsOf(d)) {
        QStringList at;
        for (const QString &id : s.slides) at << QString::number(places.value(id, -1));
        m << QStringLiteral("show %1|%2").arg(s.name, at.join(QLatin1Char(',')));
    }
    const deck::ShowSettings s = deck::showSettingsOf(d);
    const QVector<deck::CustomShow> allShows = deck::customShowsOf(d);
    const deck::CustomShow *custom = deck::customShowById(allShows, s.customShow);
    m << QStringLiteral("settings %1|loop %2|timings %3|animation %4|slides %5|%6-%7|%8").arg(int(s.type)).arg(s.looping()).arg(s.usesTimings()).arg(s.animation).arg(int(s.slides)).arg(s.from).arg(s.to)
             .arg(s.slides == deck::ShowSettings::Slides::Custom && custom ? custom->name : QString());
    return m;
}


// A number, date, or footer holder with the words and fields of a story: each part is words, or a field code when `field` is set.
struct HolderPart {
    QString text;
    bool field = false;
};

void addHolderTo(Document &d, ItemList &items, const QString &role, const QVector<HolderPart> &parts, const QRectF &rect)
{
    auto it = std::make_shared<TextItem>();
    it->role = role;
    it->rect = rect;
    it->storyId = d.createStory(QString());
    QTextCursor c(d.storyDoc(it->storyId));
    for (const HolderPart &p : parts) {
        QTextCharFormat f;
        if (p.field) {
            f.setProperty(tp::Field, p.text);
            c.insertText(QString(QChar::ObjectReplacementCharacter), f);
        } else {
            c.insertText(p.text, f);
        }
    }
    items.push_back(it);
}

// The words of each text of a list of objects, a field shown as its code in braces ("Page {page}"); the texts with nothing in them are left out.
QStringList shownTexts(const Document &d, const ItemList &items, const QString &role = QString())
{
    QStringList out;
    for (const auto &it : items) {
        if (it->type() != ItemType::Text || (!role.isEmpty() && it->role != role)) continue;
        const QTextDocument *story = d.storyDoc(static_cast<const TextItem &>(*it).storyId);
        if (!story) continue;
        QString shown;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
            for (auto f = b.begin(); !f.atEnd(); ++f) {
                const QString code = f.fragment().charFormat().stringProperty(tp::Field);
                shown += code.isEmpty() ? f.fragment().text() : QStringLiteral("{%1}").arg(code);
            }
        shown = shown.simplified();
        if (!shown.isEmpty()) out << shown;
    }
    return out;
}

// What an open document save and a reopen, then a save as another kind of file and a reopen, make of a deck: the two decks that come back.
QVector<std::shared_ptr<Document>> reopenedBothWays(const Document &d, QString *failed)
{
    QString err;
    const QByteArray odp = deck::exportOdp(d, false, &err);
    std::shared_ptr<Document> first = odp.isEmpty() ? nullptr : std::shared_ptr<Document>(deck::importOdp(odp, &err));
    if (!first) {
        *failed = QStringLiteral("open document: ") + err;
        return {};
    }
    const QByteArray pptx = deck::exportPresentation(*first, &err);
    std::shared_ptr<Document> second = pptx.isEmpty() ? nullptr : std::shared_ptr<Document>(deck::importPresentation(pptx, &err));
    if (!second) {
        *failed = QStringLiteral("presentation: ") + err;
        return {};
    }
    return {first, second};
}

// The slide masters' and layouts' holders of a role, as the words they show.
QStringList masterHolders(const Document &d, const QString &role)
{
    QStringList out;
    for (const auto &m : d.masters) out << shownTexts(d, m->items, role);
    return out;
}

// A presentation saved as .odp with the limits of the reader at `lim`, and read again with the same: what the save said, and what the opening said.
struct OdpHeld {
    std::unique_ptr<Document> back;
    QStringList saved, opened;
    QString error;
};

OdpHeld saveHeldAndReopen(const Document &d, const deck::OdpLimits &lim, const QString &path)
{
    struct Reset { ~Reset() { deck::resetOdpLimits(); } } reset;
    deck::setOdpLimits(lim);
    OdpHeld r;
    if (!deck::saveOdpFile(d, path, &r.error, &r.saved)) return r;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return r;
    r.back = deck::importOdp(f.readAll(), &r.error, &r.opened);
    return r;
}

// The total of the sound files that the readers keep, lowered for one test and put back, even when the test fails.
struct SoundTotal {
    qint64 most = deck::gMostSoundBytes.load();
    explicit SoundTotal(qint64 total) { deck::gMostSoundBytes = total; }
    ~SoundTotal() { deck::gMostSoundBytes = most; }
};

// A sound file of `size` bytes that is not like another of the same `tag`.
QByteArray soundFileOf(int size, char tag)
{
    QByteArray b("RIFF\0\0\0\0WAVE", 12);
    return b + QByteArray(size - 12, tag);
}

std::shared_ptr<TextItem> textBoxOf(Document &d, const QString &text);

// The limits of the reader lowered for a test that asks for the held copy itself, and put back.
struct LowerLimits {
    explicit LowerLimits(const deck::OdpLimits &lim) { deck::setOdpLimits(lim); }
    ~LowerLimits() { deck::resetOdpLimits(); }
};

// A slide with a text object for each of the placeholder types.
void addHolderSlide(Document &d, const QStringList &types)
{
    deck::addSlide(d, *deck::layoutOfType(d, QStringLiteral("blank")));
    Page &page = *d.pages.last();
    page.items.clear();
    int content = 0;
    for (const QString &type : types) {
        auto t = textBoxOf(d, type);
        t->role = deck::placeholderRole(type, type == QLatin1String("obj") ? ++content : 0);
        page.items.push_back(t);
    }
}

int holdersOnPage(const Page &page)
{
    int n = 0;
    for (const ItemPtr &it : page.items) n += it->role.startsWith(QLatin1String("ph:"));
    return n;
}

// The effects of a sequence, the groups a click on an object starts with them.
int effectCount(const deck::AnimSequence &seq)
{
    int n = int(seq.effects.size());
    for (const deck::TriggerSeq &t : seq.triggers) n += int(t.effects.size());
    return n;
}

// The lines of a list that hold `word`.
QStringList linesWith(const QStringList &list, const QString &word)
{
    return list.filter(word);
}

const TableItem *firstTableOn(const Page &page)
{
    for (const ItemPtr &it : page.items)
        if (it->type() == ItemType::Table) return static_cast<const TableItem *>(it.get());
    return nullptr;
}

std::shared_ptr<TableItem> tableOf(Document &d, int rows, int cols, const QString &text)
{
    auto table = std::make_shared<TableItem>();
    table->rect = QRectF(20, 20, 40.0 * cols, 20.0 * rows);
    table->rows = rows;
    table->cols = cols;
    table->colW = QVector<double>(cols, 40);
    table->rowH = QVector<double>(rows, 20);
    table->cells.resize(rows * cols);
    for (TableCell &cell : table->cells) cell.storyId = d.createStory(text);
    return table;
}

std::shared_ptr<TextItem> textBoxOf(Document &d, const QString &text)
{
    auto t = std::make_shared<TextItem>();
    t->rect = QRectF(10, 10, 300, 100);
    t->storyId = d.createStory(text);
    return t;
}

QStringList textBoxesOf(const Document &d, const Page &page)
{
    QStringList out;
    for (const ItemPtr &it : page.items)
        if (it->type() == ItemType::Text) out << d.storyDoc(static_cast<const TextItem &>(*it).storyId)->toPlainText();
    return out;
}

} // namespace

class DeckOdpTests : public QObject {
    Q_OBJECT

    int m_validatedBefore = 0;

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); m_validatedBefore = odfcheck::validatedParts(); }
    void cleanupTestCase() { ODF_ASSERT_VALIDATED(m_validatedBefore); }

    // Presentation files open through one function that looks at the file, not
    // its name: the old binary format by its compound file signature.
    void presentationFilesOpenByTheirFormat()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.ppt"));
        QFile out(path);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(buildPpt());
        out.close();
        QString err;
        auto d = deck::importAnyPresentationFile(path, &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages.size()), 2);

        // The name doesn't decide it.
        const QString renamed = dir.filePath(QStringLiteral("talk.pptx"));
        QVERIFY(QFile::copy(path, renamed));
        auto again = deck::importAnyPresentationFile(renamed, &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(int(again->pages.size()), 2);

        // A newer presentation goes to the reader for its format; other files say they aren't presentations.
        err.clear();
        QFile junk(dir.filePath(QStringLiteral("junk.pptx")));
        QVERIFY(junk.open(QIODevice::WriteOnly));
        junk.write("PK nothing");
        junk.close();
        QVERIFY(!deck::importAnyPresentationFile(junk.fileName(), &err));
        QVERIFY(!err.isEmpty());
        err.clear();
        QVERIFY(!deck::importAnyPresentationFile(dir.filePath(QStringLiteral("missing.ppt")), &err));
        QVERIFY(!err.isEmpty());
    }

    // Open document presentations open by what they are, not what they are called: the type the ZIP starts
    // with says so, a template is a presentation too, and another kind of open document says what it is.
    void openDocumentPresentationsOpenByTheirType()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto write = [&](const QString &name, const QByteArray &bytes) {
            QFile f(dir.filePath(name));
            if (!f.open(QIODevice::WriteOnly)) return QString();
            f.write(bytes);
            return f.fileName();
        };
        const QByteArray odp = odptest::sampleOdp();
        QString err;
        auto d = deck::importAnyPresentationFile(write(QStringLiteral("talk.odp"), odp), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages.size()), 4);
        QVERIFY(d->fromFile);
        // The name doesn't decide it, and a template is opened as a new presentation.
        d = deck::importAnyPresentationFile(write(QStringLiteral("talk.pptx"), odp), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages.size()), 4);
        const QByteArray template_ = odptest::odpZip(odptest::sampleContent(), odptest::odpStyles(), {}, "application/vnd.oasis.opendocument.presentation-template");
        d = deck::importAnyPresentationFile(write(QStringLiteral("design.otp"), template_), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages.size()), 4);
        // One whose type is not the first entry of its ZIP (or is deflated) is found by its parts.
        const QByteArray late = odptest::odpZip(odptest::sampleContent(), odptest::odpStyles(), {{QStringLiteral("Pictures/a.png"), odptest::png(8, 8, Qt::red)}},
                                                 "application/vnd.oasis.opendocument.presentation", QString(), false);
        QVERIFY(!deck::looksLikeOpenDocument(late.left(128)));
        d = deck::importAnyPresentationFile(write(QStringLiteral("late.odp"), late), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(d->pages.size()), 4);
        // What was left out is said, one note a line.
        QVERIFY2(err.contains(QStringLiteral("animation effect")), qPrintable(err));
        // Other kinds of open document, and the other formats' files, go where they go.
        const QByteArray text = odptest::odpZip(odptest::sampleContent(), odptest::odpStyles(), {}, "application/vnd.oasis.opendocument.text");
        err.clear();
        QVERIFY(!deck::importAnyPresentationFile(write(QStringLiteral("letter.odt"), text), &err));
        QVERIFY2(err.contains(QStringLiteral("text document")), qPrintable(err));
        QVERIFY(deck::looksLikeOpenDocument(odp.left(128)));
        QVERIFY(!deck::looksLikeOpenDocument(buildPpt().left(128)));
        QVERIFY(!deck::looksLikeOpenDocument(pack(samplePptx()).left(128)));
    }

    // The page size is the slide size; the master page is a slide master with its drawing, background,
    // and placeholders; its layouts are the ones the slides use and the four every presentation has.
    void odpReadsSizeMastersAndLayouts()
    {
        QString err;
        QStringList skipped;
        auto d = deck::importOdp(odptest::sampleOdp(), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(d->slideText);
        QVERIFY(std::abs(d->pageSize().width() - 28 / 2.54 * 72) < 0.01);
        QVERIFY(std::abs(d->pageSize().height() - 15.75 / 2.54 * 72) < 0.01);
        QCOMPARE(d->setup.sheet, d->pageSize());
        QCOMPARE(d->setup.sizeName, QStringLiteral("Custom"));
        QCOMPARE(d->props.title, QStringLiteral("Quarterly"));
        QCOMPARE(d->props.author, QStringLiteral("Pat"));

        QCOMPARE(int(d->masters.size()), 5);
        const MasterPage &master = *d->masters[0];
        QVERIFY(deck::isSlideMaster(master));
        QCOMPARE(master.name, QStringLiteral("Warm"));
        QCOMPARE(master.background.type, Fill::Solid);
        QCOMPARE(master.background.color.rgbValue(), QColor(0xFF, 0xF2, 0xCC));
        // Its band, then its prompts: the title and the outline (the slide master's body), the date, footer, and number.
        QStringList roles;
        for (const auto &it : master.items) roles << it->role;
        QCOMPARE(roles, (QStringList{QString(), "ph:title", "ph:body:1", "ph:dt", "ph:ftr", "ph:sldNum"}));
        QCOMPARE(master.items[0]->type(), ItemType::Shape);
        QCOMPARE(master.items[0]->fill.color.rgbValue(), QColor(0xC5, 0x5A, 0x11));
        QVERIFY(std::abs(master.items[0]->rect.y() - 15.25 / 2.54 * 72) < 0.01);
        QVERIFY(std::abs(master.items[1]->rect.x() - 1.4 / 2.54 * 72) < 0.01);
        QVERIFY(std::abs(master.items[1]->rect.width() - 25.199 / 2.54 * 72) < 0.01);
        QCOMPARE(textOf(*d, *master.items[1]), QStringLiteral("Master title: change its look here"));
        QCOMPARE(static_cast<const TextItem *>(master.items[1].get())->valign, VAlign::Middle);

        QStringList types;
        for (MasterPage *l : deck::layouts(*d)) {
            QCOMPARE(l->baseId, master.id);
            types << deck::layoutType(*l);
        }
        QCOMPARE(types, (QStringList{"title", "obj", "titleOnly", "blank"}));
        // The slides stand on the layouts their placeholders make.
        QCOMPARE(deck::layoutType(*d->masterFor(*d->pages[0])), QStringLiteral("title"));
        QCOMPARE(deck::layoutType(*d->masterFor(*d->pages[1])), QStringLiteral("obj"));
        QCOMPARE(deck::layoutType(*d->masterFor(*d->pages[2])), QStringLiteral("blank"));
        QCOMPARE(deck::slideMasterOf(*d, 1), master.id);
        QCOMPARE(deck::layoutOfType(*d, QStringLiteral("obj"))->items[0]->role, QStringLiteral("ph:title"));
        QCOMPARE(deck::layoutOfType(*d, QStringLiteral("title"))->items[0]->role, QStringLiteral("ph:ctrTitle"));
        // A new slide on a layout has its placeholders, with the formatting of the master's.
        const int added = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        QStringList made;
        for (const auto &it : d->pages[added]->items) made << deck::placeholderType(*it);
        QVERIFY(made.contains(QStringLiteral("title")) && made.contains(QStringLiteral("obj")));
        // The notes pages' size, and the notes.
        QVERIFY(std::abs(d->appData.value(QStringLiteral("notesSize")).toObject().value(QStringLiteral("w")).toDouble() - 21.59 / 2.54 * 72) < 0.01);
        QCOMPARE(deck::notesText(*d, *d->pages[0]), QStringLiteral("Say hello first\nThen the numbers"));
        // The theme's fonts are the title's and the outline's.
        QCOMPARE(deck::themeOf(*d).headingFont, QStringLiteral("Trebuchet MS"));
        // A slide of its own look: hidden, on a background of its own, without the master's drawing.
        QVERIFY(d->pages[3]->hidden);
        QVERIFY(!d->pages[3]->showMasterItems);
        QCOMPARE(d->pages[3]->background.color.rgbValue(), QColor(0x11, 0x22, 0x33));
        QVERIFY(!d->pages[1]->hidden && d->pages[1]->showMasterItems && d->pages[1]->background.isNone());
        QRegularExpressionMatch lost = QRegularExpression(QStringLiteral("(\\d+) animation effect")).match(skipped.join(QLatin1Char('\n')));
        QVERIFY2(lost.hasMatch() && lost.captured(1) == QStringLiteral("1"), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // A custom shape's equation nested thousands deep (a damaged or hostile
    // file) reads as 0 rather than running out of stack; the shape is kept.
    void odpFormulasNestOnlySoDeep()
    {
        for (const QString &formula : {QString(1000, QLatin1Char('(')) + QStringLiteral("1"), QString(100000, QLatin1Char('(')) + QStringLiteral("1"), QString(300000, QLatin1Char('-')) + QStringLiteral("1"),
                                       QStringLiteral("abs(").repeated(50000) + QStringLiteral("1")}) {
            const QString page = QStringLiteral("<draw:page draw:name=\"p1\" draw:master-page-name=\"Default\">"
                                                "<draw:custom-shape svg:width=\"4cm\" svg:height=\"4cm\" svg:x=\"1cm\" svg:y=\"1cm\">"
                                                "<draw:enhanced-geometry svg:viewBox=\"0 0 21600 21600\" draw:enhanced-path=\"M 0 0 L ?f0 0 21600 21600 Z N\">"
                                                "<draw:equation draw:name=\"f0\" draw:formula=\"")
                                 + formula + QStringLiteral("\"/></draw:enhanced-geometry></draw:custom-shape></draw:page>");
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(QString(), page)), &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(d->pages.size()), 1);
            QCOMPARE(int(d->pages[0]->items.size()), 1);
        }
    }

    // A table the file says has a header row (use-first-row-styles on the table, or its first row in table-header-rows) is read with its header row on; one that says neither is not.
    void odpReadsAHeaderRowOfATable()
    {
        const auto headerOf = [&](const QString &attrs, const QString &rows) {
            const QString page = QStringLiteral("<draw:page draw:name=\"p1\" draw:master-page-name=\"Default\"><draw:frame svg:width=\"7cm\" svg:height=\"2cm\" svg:x=\"1cm\" svg:y=\"1cm\"><table:table %1>"
                                                "<table:table-column/><table:table-column/>%2</table:table></draw:frame></draw:page>").arg(attrs, rows);
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(QString(), page)), &err);
            if (!d || d->pages.isEmpty() || d->pages[0]->items.size() != 1 || d->pages[0]->items[0]->type() != ItemType::Table) return -1;
            return int(static_cast<const TableItem *>(d->pages[0]->items[0].get())->header);
        };
        const QString row = QStringLiteral("<table:table-row><table:table-cell><text:p>a</text:p></table:table-cell><table:table-cell><text:p>b</text:p></table:table-cell></table:table-row>");
        QCOMPARE(headerOf(QStringLiteral("table:use-first-row-styles=\"true\""), row + row), 1);
        QCOMPARE(headerOf(QString(), QStringLiteral("<table:table-header-rows>") + row + QStringLiteral("</table:table-header-rows>") + row), 1);
        QCOMPARE(headerOf(QStringLiteral("table:use-first-row-styles=\"false\""), row + row), 0);
        QCOMPARE(headerOf(QString(), row + row), 0);
    }

    // The header row of a table is written (use-first-row-styles) and comes back as it was, on or off.
    void odpWritesAHeaderRowOfATable()
    {
        for (bool header : {true, false}) {
            auto d = deck::newPresentation();
            auto table = std::make_shared<TableItem>();
            table->rect = QRectF(50, 100, 200, 60);
            table->rows = table->cols = 2;
            table->colW = {100, 100};
            table->rowH = {30, 30};
            table->cells.resize(4);
            for (TableCell &cell : table->cells) cell.storyId = d->createStory(QStringLiteral("x"));
            table->header = header;
            d->pages[0]->items.push_back(table);
            QString err;
            const QByteArray bytes = deck::exportOdp(*d, false, &err);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            auto back = deck::importOdp(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            const TableItem *found = nullptr;
            for (const auto &it : back->pages[0]->items)
                if (it->type() == ItemType::Table) found = static_cast<const TableItem *>(it.get());
            QVERIFY(found);
            QCOMPARE(found->header, header);
        }
    }

    // A slide number with words of its own ("Page 3") or a date field with words beside it is written as an object with those words, not as the display switch that shows the master's
    // number or date alone: the words come back, with the field's kind, and nothing twice, after the open document file and after the other kind of file. A number with nothing
    // but the field still goes as the switch (no object of its own).
    void aNumberOrDateWithWordsKeepsItsWords()
    {
        auto d = deck::newPresentation();
        addHolderTo(*d, d->pages[0]->items, QStringLiteral("ph:sldNum"), {{QStringLiteral("Launch Vehicle Page "), false}, {QStringLiteral("page"), true}}, QRectF(500, 500, 200, 30));
        addHolderTo(*d, d->pages[0]->items, QStringLiteral("ph:dt"), {{QStringLiteral("Filed January 15, 2004 "), false}, {QStringLiteral("date:M/d/yyyy"), true}}, QRectF(10, 500, 200, 30));
        QString failed;
        const auto both = reopenedBothWays(*d, &failed);
        QVERIFY2(both.size() == 2, qPrintable(failed));
        for (const auto &back : both) {
            const QStringList shown = shownTexts(*back, back->pages[0]->items);
            QCOMPARE(shown.count(QStringLiteral("Launch Vehicle Page {page}")), 1);
            QCOMPARE(shown.count(QStringLiteral("Filed January 15, 2004 {date:M/d/yyyy}")), 1);
            QCOMPARE(shown.join(QLatin1Char('|')).count(QStringLiteral("{page}")), 1);   // (nothing doubled: the switch of the page adds none)
            QCOMPARE(shown.join(QLatin1Char('|')).count(QStringLiteral("{date")), 1);
        }
    }

    // A footer with a field beside its words ("Foot {page}") comes back with the field: the page's footer text is words only.
    void aFooterWithAFieldKeepsTheField()
    {
        auto d = deck::newPresentation();
        addHolderTo(*d, d->pages[0]->items, QStringLiteral("ph:ftr"), {{QStringLiteral("Foot "), false}, {QStringLiteral("page"), true}}, QRectF(200, 500, 200, 30));
        QString failed;
        const auto both = reopenedBothWays(*d, &failed);
        QVERIFY2(both.size() == 2, qPrintable(failed));
        for (const auto &back : both) {
            const QStringList shown = shownTexts(*back, back->pages[0]->items);
            QCOMPARE(shown.count(QStringLiteral("Foot {page}")), 1);
            QCOMPARE(shown.join(QLatin1Char('|')).count(QStringLiteral("{page}")), 1);
        }
    }

    // A box that holds two fields and no words keeps both (the number and the date), each as its own kind.
    void aBoxOfTwoFieldsKeepsBoth()
    {
        auto d = deck::newPresentation();
        addHolderTo(*d, d->pages[0]->items, QStringLiteral("ph:sldNum"), {{QStringLiteral("page"), true}, {QStringLiteral("date:M/d/yyyy"), true}}, QRectF(500, 500, 200, 30));
        QString failed;
        const auto both = reopenedBothWays(*d, &failed);
        QVERIFY2(both.size() == 2, qPrintable(failed));
        for (const auto &back : both) {
            const QStringList shown = shownTexts(*back, back->pages[0]->items);
            QCOMPARE(shown.count(QStringLiteral("{page}{date:M/d/yyyy}")), 1);
            QCOMPARE(shown.join(QLatin1Char('|')).count(QStringLiteral("{page}")), 1);
        }
    }

    // A number box of typed words with no field in it ("Page 3") stays typed words: it does not come back as the live slide number.
    void aTypedPageNumberStaysTypedWords()
    {
        auto d = deck::newPresentation();
        addHolderTo(*d, d->pages[0]->items, QStringLiteral("ph:sldNum"), {{QStringLiteral("Page 3"), false}}, QRectF(500, 500, 200, 30));
        QString failed;
        const auto both = reopenedBothWays(*d, &failed);
        QVERIFY2(both.size() == 2, qPrintable(failed));
        for (const auto &back : both) {
            const QStringList shown = shownTexts(*back, back->pages[0]->items);
            QCOMPARE(shown.count(QStringLiteral("Page 3")), 1);
            QVERIFY2(!shown.join(QLatin1Char('|')).contains(QStringLiteral("{page}")), qPrintable(shown.join(QLatin1Char('|'))));
        }
    }

    // The same on the slide master: the words beside its number or date field come back with the field, once; the number alone stays the number; words typed with no field
    // (a date, a number, a footer) stay words.
    void aMasterNumberOrDateWithWordsKeepsItsWords()
    {
        for (const int mode : {0, 1, 2}) {   // words and a field, a field alone, words alone
            auto d = deck::newPresentation();
            int changed = 0;
            for (const auto &m : d->masters)
                for (const auto &it : m->items) {
                    if (it->type() != ItemType::Text || (it->role != QLatin1String("ph:sldNum") && it->role != QLatin1String("ph:dt") && it->role != QLatin1String("ph:ftr"))) continue;
                    const bool number = it->role == QLatin1String("ph:sldNum"), footer = it->role == QLatin1String("ph:ftr");
                    QVector<HolderPart> parts;
                    if (mode == 2) parts << HolderPart{number ? QStringLiteral("Page 3") : footer ? QStringLiteral("Foot") : QStringLiteral("Jan 15"), false};
                    else if (footer) continue;
                    else {
                        if (mode == 0) parts << HolderPart{number ? QStringLiteral("Page ") : QStringLiteral("Filed "), false};
                        parts << HolderPart{number ? QStringLiteral("page") : QStringLiteral("date:M/d/yyyy"), true};
                    }
                    QTextCursor c(d->storyDoc(static_cast<TextItem &>(*it).storyId));
                    c.select(QTextCursor::Document);
                    c.removeSelectedText();
                    for (const HolderPart &p : parts) {
                        QTextCharFormat f;
                        if (p.field) f.setProperty(tp::Field, p.text);
                        c.insertText(p.field ? QString(QChar::ObjectReplacementCharacter) : p.text, f);
                    }
                    ++changed;
                }
            QVERIFY(changed > 0);
            QString failed;
            const auto both = reopenedBothWays(*d, &failed);
            QVERIFY2(both.size() == 2, qPrintable(failed));
            for (const auto &back : both) {
                const QStringList numbers = masterHolders(*back, QStringLiteral("ph:sldNum")), dates = masterHolders(*back, QStringLiteral("ph:dt")), footers = masterHolders(*back, QStringLiteral("ph:ftr"));
                QVERIFY2(!numbers.isEmpty() && !dates.isEmpty(), qPrintable(QString::number(mode)));
                for (const QString &n : numbers) QCOMPARE(n, mode == 0 ? QStringLiteral("Page {page}") : mode == 1 ? QStringLiteral("{page}") : QStringLiteral("Page 3"));
                for (const QString &t : dates) QCOMPARE(t, mode == 0 ? QStringLiteral("Filed {date:M/d/yyyy}") : mode == 1 ? QStringLiteral("{date:M/d/yyyy}") : QStringLiteral("Jan 15"));
                if (mode == 2) for (const QString &t : footers) QCOMPARE(t, QStringLiteral("Foot"));
            }
        }
    }

    // An arc, a bracket, and a brace (shapes with no fill of their own) are written with their preset and come back as themselves, with the adjustments they had, not as boxes.
    void odpKeepsAnOpenShapeAsItself()
    {
        for (const QString &id : {QStringLiteral("arc"), QStringLiteral("leftBracket"), QStringLiteral("rightBrace"), QStringLiteral("chord")}) {
            auto d = deck::newPresentation();
            auto shape = std::make_shared<ShapeItem>();
            shape->rect = QRectF(50, 100, 200, 60);
            shape->shape = id;
            shape->adj = {0.25, 0.5};
            d->pages[0]->items.push_back(shape);
            QString err;
            const QByteArray bytes = deck::exportOdp(*d, false, &err);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            auto back = deck::importOdp(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            const ShapeItem *found = nullptr;
            for (const auto &it : back->pages[0]->items)
                if (it->type() == ItemType::Shape) found = static_cast<const ShapeItem *>(it.get());
            QVERIFY2(found, qPrintable(id));
            QCOMPARE(found->shape, id);
            const QVector<double> want = shapeAdj(id, shape->adj), got = shapeAdj(id, found->adj);
            QCOMPARE(got.size(), want.size());
            for (int i = 0; i < want.size(); ++i) QVERIFY2(std::abs(got[i] - want[i]) < 0.02, qPrintable(id + QStringLiteral(" adjustment %1: %2 for %3").arg(i).arg(got[i]).arg(want[i])));
        }
    }

    // Text takes what its styles give it: the placeholder's presentation style, the automatic styles of
    // paragraphs and spans, the sizes in percent, and the bullets and numbers of the list styles.
    void odpReadsTextAndLists()
    {
        QString err;
        auto d = deck::importOdp(odptest::sampleOdp(), &err);
        QVERIFY2(d, qPrintable(err));
        // The title slide: a title with a subtitle beside it is the centered one.
        const Page &first = *d->pages[0];
        QCOMPARE(int(first.items.size()), 2);
        QCOMPARE(first.items[0]->role, QStringLiteral("ph:ctrTitle"));
        QCOMPARE(first.items[1]->role, QStringLiteral("ph:subTitle:1"));
        QCOMPARE(first.title, QStringLiteral("Quarterly results"));
        QCOMPARE(textOf(*d, *first.items[0]), QStringLiteral("Quarterly results"));
        const QTextDocument *title = d->storyDoc(static_cast<const TextItem *>(first.items[0].get())->storyId);
        QTextBlock block = title->begin();
        QCOMPARE(block.blockFormat().alignment(), Qt::AlignHCenter);
        QVector<QTextFragment> fragments;
        for (auto it = block.begin(); !it.atEnd(); ++it) fragments << it.fragment();
        QCOMPARE(int(fragments.size()), 2);
        const QTextCharFormat a = fragments[0].charFormat(), b = fragments[1].charFormat();
        QCOMPARE(a.fontPointSize(), 44.0);
        QCOMPARE(a.fontWeight(), int(QFont::Bold));
        QCOMPARE(a.fontFamilies().toStringList(), QStringList{"Trebuchet MS"});
        QCOMPARE(a.foreground().color(), QColor(0x1F, 0x38, 0x64));
        QVERIFY(!a.fontItalic());
        QVERIFY(b.fontItalic());
        QCOMPARE(b.underlineStyle(), QTextCharFormat::SingleUnderline);
        QCOMPARE(b.foreground().color(), QColor(Qt::red));
        QCOMPARE(b.fontPointSize(), 44.0);
        QCOMPARE(static_cast<const TextItem *>(first.items[0].get())->valign, VAlign::Middle);
        // Text with no color of its own is black on a light page.
        const QTextDocument *sub = d->storyDoc(static_cast<const TextItem *>(first.items[1].get())->storyId);
        QCOMPARE(sub->begin().begin().fragment().charFormat().foreground().color(), QColor(Qt::black));
        QCOMPARE(sub->begin().begin().fragment().charFormat().fontPointSize(), 32.0);

        // The second slide: the outline's bullets, in levels, and what follows the list.
        const Page &second = *d->pages[1];
        QCOMPARE(second.items[1]->role, QStringLiteral("ph:obj:1"));
        const QTextDocument *outline = d->storyDoc(static_cast<const TextItem *>(second.items[1].get())->storyId);
        QCOMPARE(outline->blockCount(), 3);
        QTextBlock one = outline->begin(), two = one.next(), three = two.next();
        QCOMPARE(one.text(), QStringLiteral("First point"));
        QCOMPARE(two.text(), QStringLiteral("Second point"));
        QCOMPARE(three.text(), QStringLiteral("Plain third"));
        QVERIFY(one.textList());
        QVERIFY(two.textList());
        QVERIFY(!three.textList());
        // The big round bullet of the symbol font, drawn at 45%, is the usual bullet at full size.
        QCOMPARE(one.textList()->format().property(tp::BulletChar).toString(), QStringLiteral("•"));
        QCOMPARE(two.textList()->format().property(tp::BulletChar).toString(), QStringLiteral("–"));
        QCOMPARE(two.blockFormat().property(tp::ListLevel).toInt(), 1);
        // The label is at the space before; the text starts a label's width on.
        QVERIFY(std::abs(one.blockFormat().leftMargin() - 1.2 / 2.54 * 72) < 0.05);
        QVERIFY(std::abs(one.blockFormat().textIndent() + 0.9 / 2.54 * 72) < 0.05);
        QVERIFY(std::abs(two.blockFormat().leftMargin() - 2.4 / 2.54 * 72) < 0.05);
        // The outline's levels have their own sizes (32 and 28 points), the spans theirs (150%, a superscript), the paragraph's style its alignment.
        QCOMPARE(one.begin().fragment().charFormat().fontPointSize(), 32.0);
        QCOMPARE(two.begin().fragment().charFormat().fontPointSize(), 28.0);
        QCOMPARE(two.blockFormat().alignment(), Qt::AlignRight);
        QCOMPARE(two.begin().fragment().text(), QStringLiteral("Second "));
        auto lastFragment = [](const QTextBlock &blk) { QTextFragment f; for (auto it = blk.begin(); !it.atEnd(); ++it) f = it.fragment(); return f; };
        QCOMPARE(lastFragment(two).charFormat().fontPointSize(), 42.0);
        QCOMPARE(lastFragment(two).charFormat().verticalAlignment(), QTextCharFormat::AlignSuperScript);
        // Space above the paragraphs, from the outline's styles.
        QVERIFY(std::abs(one.blockFormat().topMargin() - 0.5 / 2.54 * 72) < 0.05);
        QVERIFY(std::abs(two.blockFormat().topMargin() - 0.4 / 2.54 * 72) < 0.05);

        // A text box of its own: numbers from the list style (starting at 3), and a link.
        const TextItem *box = nullptr, *link = nullptr;
        for (const auto &it : second.items)
            if (it->type() == ItemType::Text && it->role.isEmpty()) (box ? link : box) = static_cast<const TextItem *>(it.get());
        QVERIFY(box && link);
        const QTextDocument *numbers = d->storyDoc(box->storyId);
        QVERIFY(numbers->begin().textList());
        QCOMPARE(numbers->begin().textList()->format().style(), QTextListFormat::ListDecimal);
        QCOMPARE(numbers->begin().textList()->format().start(), 3);
        QCOMPARE(numbers->begin().textList()->format().property(tp::NumberFormat).toInt(), 1);
        QCOMPARE(numbers->blockCount(), 2);
        const QTextDocument *linked = d->storyDoc(link->storyId);
        // A link to a file is kept as a link (a program is refused when it is clicked in the show, never run on opening).
        QCOMPARE(linked->toPlainText(), QStringLiteral("Visit the site now run"));
        QStringList hrefs;
        for (auto it = linked->begin().begin(); !it.atEnd(); ++it) hrefs << it.fragment().charFormat().anchorHref();
        QCOMPARE(hrefs, (QStringList{QString(), "https://example.com/a?b=1&c=2", QString(), "file:///opt/tools/start.sh"}));
        QVERIFY(office::isProgramFile(hrefs.last()));   // (by its ending, on every system: /bin/sh was a program only where it exists, so Windows failed; Nov 15 2026)
    }

    // Pictures with their crop, shapes by their type or their path, lines with arrows, groups, tables with
    // spans, turns, transitions, and the footers a slide shows.
    void odpReadsObjects()
    {
        QString err;
        auto d = deck::importOdp(odptest::sampleOdp(), &err);
        QVERIFY2(d, qPrintable(err));
        auto near = [](double a, double b) { return std::abs(a - b) < 0.05; };
        const double cm = 72 / 2.54;
        // The picture: a frame with a crop (7.5, 15, 3.75, and 30 points of a 150 by 75 point picture).
        const Page &second = *d->pages[1];
        const PictureItem *pic = nullptr;
        for (const auto &it : second.items)
            if (it->type() == ItemType::Picture) pic = static_cast<const PictureItem *>(it.get());
        QVERIFY(pic);
        QVERIFY(!pic->imageId.isEmpty());
        QCOMPARE(d->imageSize(pic->imageId), QSize(200, 100));
        QVERIFY(near(pic->rect.x(), 2 * cm) && near(pic->rect.y(), 10 * cm) && near(pic->rect.width(), 100) && near(pic->rect.height(), 50));
        QVERIFY2(near(pic->imgRect.x(), -0.2 * 100 / 0.7) && near(pic->imgRect.width(), 100 / 0.7), qPrintable(QString::number(pic->imgRect.x())));
        QVERIFY(near(pic->imgRect.y(), -0.1 * 50 / 0.85) && near(pic->imgRect.height(), 50 / 0.85));
        QVERIFY(pic->flipH);
        QVERIFY(pic->stroke.isNone());

        const Page &third = *d->pages[2];
        QVector<const Item *> items;
        for (const auto &it : third.items) items << it.get();
        // A custom shape by the type the standard names, with the fill and its opacity.
        QCOMPARE(items[0]->type(), ItemType::Shape);
        const auto *arrow = static_cast<const ShapeItem *>(items[0]);
        QCOMPARE(arrow->shape, QStringLiteral("rightArrow"));
        QCOMPARE(arrow->fill.color.rgbValue(), QColor(0x33, 0x66, 0xCC));
        QVERIFY(near(arrow->fill.transparency, 0.5));
        QVERIFY(arrow->stroke.isNone());
        QVERIFY(near(arrow->rect.x(), 1 * cm) && near(arrow->rect.width(), 4 * cm));
        QCOMPARE(static_cast<const ShapeItem *>(items[1])->shape, QStringLiteral("ellipse"));
        // Its text, which a shape keeps in a story of its own.
        QVERIFY(!static_cast<const ShapeItem *>(items[1])->storyId.isEmpty());
        QCOMPARE(d->storyDoc(static_cast<const ShapeItem *>(items[1])->storyId)->toPlainText(), QStringLiteral("Round"));
        // One whose type is no preset is drawn from its path.
        const auto *freeform = static_cast<const ShapeItem *>(items[2]);
        QVERIFY(!freeform->customPath.isEmpty());
        QVERIFY(near(freeform->customPath.boundingRect().width(), freeform->rect.width()) && near(freeform->customPath.boundingRect().height(), freeform->rect.height()));
        QVERIFY(near(freeform->rect.width(), 5 * cm) && near(freeform->rect.height(), 2.5 * cm));
        // A line with its width, color, and an arrow at its end.
        QCOMPARE(items[3]->type(), ItemType::Line);
        const auto *line = static_cast<const LineItem *>(items[3]);
        QVERIFY(near(line->p1.x(), 1 * cm) && near(line->p1.y(), 8 * cm) && near(line->p2.x(), 9 * cm) && near(line->p2.y(), 9 * cm));
        QVERIFY(near(line->stroke.width, 0.1 * cm));
        QCOMPARE(line->stroke.color.rgbValue(), QColor(0x00, 0x33, 0x00));
        QCOMPARE(line->stroke.endArrow, Arrow::Triangle);
        QCOMPARE(line->stroke.startArrow, Arrow::None);
        // A group has its objects, placed on the page.
        QCOMPARE(items[4]->type(), ItemType::Group);
        const auto *group = static_cast<const GroupItem *>(items[4]);
        QCOMPARE(int(group->children.size()), 2);
        QVERIFY(near(group->children[0]->rect.x(), 2 * cm) && near(group->children[1]->rect.x(), 5 * cm));
        QVERIFY(near(group->rect.width(), 5 * cm) && near(group->rect.height(), 3 * cm));
        // A table: its columns and rows, a merged cell, the cells' fills, borders, and margins.
        QCOMPARE(items[5]->type(), ItemType::Table);
        const auto *table = static_cast<const TableItem *>(items[5]);
        QCOMPARE(table->rows, 2);
        QCOMPARE(table->cols, 2);
        QVERIFY(near(table->colW[0], 3 * cm) && near(table->colW[1], 4 * cm) && near(table->rowH[0], 1 * cm));
        QVERIFY(near(table->rect.x(), 14 * cm) && near(table->rect.y(), 2 * cm));
        QCOMPARE(table->cell(0, 0).colSpan, 2);
        QVERIFY(table->cell(0, 1).covered);
        QVERIFY(!table->cell(1, 0).covered);
        QCOMPARE(d->storyDoc(table->cell(0, 0).storyId)->toPlainText(), QStringLiteral("Header"));
        QCOMPARE(d->storyDoc(table->cell(1, 1).storyId)->toPlainText(), QStringLiteral("b"));
        QCOMPARE(table->cell(1, 0).fill.color.rgbValue(), QColor(0xF9, 0xF9, 0xF9));
        QCOMPARE(table->cell(1, 0).border.left.color.rgbValue(), QColor(0xFF, 0x00, 0x00));
        QVERIFY(near(table->cell(1, 0).border.top.width, 0.5));
        QCOMPARE(table->cell(1, 0).valign, VAlign::Middle);
        QVERIFY(near(table->cell(1, 0).margins.left(), 0.1 * cm));
        // A rectangle turned a quarter counter-clockwise about its corner, then moved.
        QCOMPARE(items[6]->type(), ItemType::Shape);
        QVERIFY(near(items[6]->rotation, 270));
        QVERIFY(near(items[6]->rect.center().x(), 11 * cm) && near(items[6]->rect.center().y(), 3 * cm));
        QVERIFY(near(items[6]->rect.width(), 4 * cm) && near(items[6]->rect.height(), 2 * cm));

        // An embedded object is the picture the file keeps of it, with its description.
        QCOMPARE(items[7]->type(), ItemType::Picture);
        QVERIFY(!static_cast<const PictureItem *>(items[7])->imageId.isEmpty());
        QCOMPARE(items[7]->altText, QStringLiteral("A chart of sales"));
        QVERIFY(near(items[7]->rect.x(), 10 * cm) && near(items[7]->rect.width(), 4 * cm));

        // A chart the file keeps only a picture of in its own metafile format is drawn from its numbers.
        QCOMPARE(items[8]->type(), ItemType::Picture);
        const QString chartId = static_cast<const PictureItem *>(items[8])->imageId;
        QVERIFY(!chartId.isEmpty());
        QCOMPARE(d->images.value(chartId).format, QStringLiteral("svg"));
        const QString svg = QString::fromUtf8(d->images.value(chartId).bytes);
        // The picture's text, its pieces joined: macOS writes "Q2" as "Q" and "2".
        QStringList texts;
        static const QRegularExpression textEl(QStringLiteral("<text[^>]*>([^<]*)</text>"));
        for (auto m = textEl.globalMatch(svg); m.hasNext();) texts << m.next().captured(1).trimmed();
        const QString shown = texts.join(QString());
        QVERIFY2(shown.contains(QStringLiteral("Revenue")) && shown.contains(QStringLiteral("Q2")) && shown.contains(QStringLiteral("Sales by quarter")),
                 qPrintable(QStringLiteral("%1 bytes, text: %2").arg(svg.size()).arg(texts.join(QStringLiteral(" | ")))));

        // A picture fill that doesn't say how it fills is tiled.
        QCOMPARE(items[9]->fill.type, Fill::Texture);
        QVERIFY(items[9]->fill.tile && !items[9]->fill.imageId.isEmpty());

        // How the slide changes to the next, and when it moves on.
        const deck::Transition t = deck::transitionOf(third);
        QCOMPARE(t.type, QStringLiteral("push"));
        QCOMPARE(t.dir, QStringLiteral("r"));
        QVERIFY(near(t.duration, 1.0));
        QVERIFY(t.advanceAfter && near(*t.advanceAfter, 5));
        QVERIFY(!t.advanceOnClick);
        QCOMPARE(deck::transitionOf(*d->pages[1]), deck::Transition());
        // The footer and number the slide shows are in the places its layout has for them.
        QStringList placeholders;
        for (const auto &it : third.items) placeholders << deck::placeholderType(*it);
        QVERIFY(placeholders.contains(QStringLiteral("ftr")) && placeholders.contains(QStringLiteral("sldNum")) && !placeholders.contains(QStringLiteral("dt")));
        for (const auto &it : third.items)
            if (deck::placeholderType(*it) == QLatin1String("ftr")) QCOMPARE(textOf(*d, *it), QStringLiteral("Confidential"));
        QVERIFY(d->appData.value(QStringLiteral("footers")).toBool());
    }

    // A range of cells the file names past its table (a chart that names a million rows of a table of three) is read as far as the table goes.
    void odpChartCategoryRangeStaysInItsTable()
    {
        QString err;
        const QByteArray chart = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("North"), QStringLiteral("South"), QStringLiteral("West")}, {{4, 8, 6}}, QString(), QString(),
                                                       QString(), QString(), QStringLiteral("local-table.$A$2:.$A$3000"));
        auto d = deck::importOdp(odptest::chartDeck(chart, {QSizeF(300, 200)}), &err);
        QVERIFY2(d, qPrintable(err));
        const QVector<QByteArray> svgs = chartPictures(*d);
        QCOMPARE(svgs.size(), 1);
        QVERIFY2(svgs[0].count('<') < 700, qPrintable(QString::number(svgs[0].count('<'))));
        const QStringList texts = textsOf(svgs[0]);
        QVERIFY2(texts.join(QString()).contains(QStringLiteral("North")), qPrintable(texts.join(QLatin1Char('|'))));
        // The values' own range, and the one that names categories for series with none, are bounded the same way.
        const QByteArray values = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("North"), QStringLiteral("South")}, {{4, 8}}, QString(), QString(), QString(), QString(), QStringLiteral("local-table.$A$2:.$A$3"),
                                                        QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"));
        QString widened = QString::fromUtf8(values);
        widened.replace(QStringLiteral("$B$3\""), QStringLiteral("$B$300000\""));
        d = deck::importOdp(odptest::chartDeck(widened.toUtf8(), {QSizeF(300, 200)}), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(chartPictures(*d).value(0).count('<') < 700, qPrintable(QString::number(chartPictures(*d).value(0).count('<'))));
    }

    // A value axis has major gridlines when one of its grids is the major one, each time the file is read, and not when its only grid is minor.
    void odpChartMajorGridlinesAreReadTheSameEveryTime()
    {
        const auto picture = [](const QString &grids) {
            const QByteArray chart = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("North")}, {{4, 8}}, QString(), QString(), QString(), QString(), QString(),
                                                           QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\">") + grids + QStringLiteral("</chart:axis>"));
            QString err;
            const auto d = deck::importOdp(odptest::chartDeck(chart, {QSizeF(300, 200)}), &err);
            return d ? chartPictures(*d).value(0) : QByteArray();
        };
        const QString minor = QStringLiteral("<chart:grid chart:class=\"minor\"/>"), major = QStringLiteral("<chart:grid chart:class=\"major\"/>");
        const QByteArray withMajor = picture(major), without = picture(minor);
        QVERIFY(!withMajor.isEmpty());
        QVERIFY(withMajor != without);
        for (int i = 0; i < 40; ++i) {
            QCOMPARE(picture(minor + major), withMajor);
            QCOMPARE(picture(minor), without);
        }
    }

    // A scatter chart's points stand at the x values of the series' domain, not at 1, 2, 3.
    void odpChartScatterUsesItsDomain()
    {
        // The table as the other suite writes it: a column of y values (and the series' name above it), and the column of x values beside it.
        const QString content = QStringLiteral("<?xml version=\"1.0\"?><office:document-content") + odptest::kNs + QStringLiteral("><office:automatic-styles/><office:body><office:chart>"
            "<chart:chart chart:class=\"chart:scatter\"><chart:plot-area><chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
            "<chart:series chart:values-cell-range-address=\"local-table.$B$2:.$B$5\" chart:label-cell-address=\"local-table.$B$1\" chart:class=\"chart:scatter\"><chart:domain table:cell-range-address=\"local-table.$C$2:.$C$5\"/></chart:series>"
            "</chart:plot-area><table:table table:name=\"local-table\"><table:table-header-rows><table:table-row><table:table-cell/><table:table-cell office:value-type=\"string\"><text:p>S</text:p></table:table-cell>"
            "<table:table-cell office:value-type=\"string\"><text:p>X</text:p></table:table-cell></table:table-row></table:table-header-rows><table:table-rows>"
            "<table:table-row><table:table-cell/><table:table-cell office:value-type=\"float\" office:value=\"1\"/><table:table-cell office:value-type=\"float\" office:value=\"10\"/></table:table-row>"
            "<table:table-row><table:table-cell/><table:table-cell office:value-type=\"float\" office:value=\"2\"/><table:table-cell office:value-type=\"float\" office:value=\"20\"/></table:table-row>"
            "<table:table-row><table:table-cell/><table:table-cell office:value-type=\"float\" office:value=\"3\"/><table:table-cell office:value-type=\"float\" office:value=\"40\"/></table:table-row>"
            "<table:table-row><table:table-cell/><table:table-cell office:value-type=\"float\" office:value=\"2.5\"/><table:table-cell office:value-type=\"float\" office:value=\"80\"/></table:table-row>"
            "</table:table-rows></table:table></chart:chart></office:chart></office:body></office:document-content>");
        QString err;
        auto d = deck::importOdp(odptest::chartDeck(content.toUtf8(), {QSizeF(300, 200)}), &err);
        QVERIFY2(d, qPrintable(err));
        const QVector<QByteArray> svgs = chartPictures(*d);
        QCOMPARE(svgs.size(), 1);
        const QStringList texts = textsOf(svgs[0]);
        // The horizontal axis runs to 90 for x values to 80, and to 4.5 for the numbers 1 to 4.
        QVERIFY2(texts.contains(QStringLiteral("80")) && texts.contains(QStringLiteral("90")) && !texts.contains(QStringLiteral("4.5")), qPrintable(texts.join(QLatin1Char('|'))));
    }

    // A radar chart has markers only when the file says so on its series: "none" and nothing are the same picture, "automatic" has the markers.
    void odpRadarHasMarkersOnlyWhenTheFileSaysSo()
    {
        const auto picture = [](const QString &symbol) {
            const QString style = QStringLiteral("<style:style style:name=\"s1\" style:family=\"chart\"><style:chart-properties%1/><style:graphic-properties svg:stroke-color=\"#336699\"/></style:style>")
                                      .arg(symbol.isEmpty() ? QString() : QStringLiteral(" chart:symbol-type=\"%1\"").arg(symbol));
            QString rows;
            for (const char *name : {"a", "b", "c", "d"})
                rows += QStringLiteral("<table:table-row><table:table-cell office:value-type=\"string\"><text:p>%1</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"%2\"/></table:table-row>")
                            .arg(QLatin1String(name)).arg(1 + rows.size() % 5);
            const QString content = QStringLiteral("<?xml version=\"1.0\"?><office:document-content") + odptest::kNs + QStringLiteral("><office:automatic-styles>") + style + QStringLiteral("</office:automatic-styles><office:body><office:chart>"
                "<chart:chart chart:class=\"chart:radar\"><chart:plot-area><chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
                "<chart:series chart:values-cell-range-address=\"local-table.$B$1:.$B$4\" chart:class=\"chart:radar\" chart:style-name=\"s1\"/>"
                "</chart:plot-area><table:table table:name=\"local-table\"><table:table-rows>") + rows + QStringLiteral("</table:table-rows></table:table></chart:chart></office:chart></office:body></office:document-content>");
            QString err;
            const auto d = deck::importOdp(odptest::chartDeck(content.toUtf8(), {QSizeF(300, 200)}), &err);
            return d ? chartPictures(*d).value(0) : QByteArray();
        };
        const QByteArray none = picture(QStringLiteral("none")), nothing = picture(QString()), automatic = picture(QStringLiteral("automatic"));
        QVERIFY(!none.isEmpty());
        QVERIFY(none == nothing);
        QVERIFY(none != automatic);
    }

    // A bubble chart is read with its sizes (the series' values), its x values (the first domain), and its y values (the second domain), and drawn with a circle for each point, the area in proportion to the size.
    void odpBubbleChartIsReadWithItsSizesAndDrawnAsBubbles()
    {
        QString rows;
        const double xs[] = {20, 50, 80}, ys[] = {4, 5, 6}, sizes[] = {100, 25, 0};
        for (int i = 0; i < 3; ++i)
            rows += QStringLiteral("<table:table-row><table:table-cell office:value-type=\"string\"><text:p>r%1</text:p></table:table-cell><table:table-cell office:value-type=\"float\" office:value=\"%2\"/>"
                                   "<table:table-cell office:value-type=\"float\" office:value=\"%3\"/><table:table-cell office:value-type=\"float\" office:value=\"%4\"/></table:table-row>")
                        .arg(i).arg(xs[i]).arg(ys[i]).arg(sizes[i]);
        const QString content = QStringLiteral("<?xml version=\"1.0\"?><office:document-content") + odptest::kNs + QStringLiteral("><office:body><office:chart>"
            "<chart:chart chart:class=\"chart:bubble\"><chart:plot-area><chart:axis chart:dimension=\"x\" chart:name=\"primary-x\"/><chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"
            "<chart:series chart:values-cell-range-address=\"local-table.$D$1:.$D$3\" chart:class=\"chart:bubble\"><chart:domain table:cell-range-address=\"local-table.$B$1:.$B$3\"/>"
            "<chart:domain table:cell-range-address=\"local-table.$C$1:.$C$3\"/></chart:series>"
            "</chart:plot-area><table:table table:name=\"local-table\"><table:table-rows>") + rows + QStringLiteral("</table:table-rows></table:table></chart:chart></office:chart></office:body></office:document-content>");
        QString err;
        const auto d = deck::importOdp(odptest::chartDeck(content.toUtf8(), {QSizeF(300, 200)}), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray svg = chartPictures(*d).value(0);
        QVERIFY(!svg.isEmpty());
        // two bubbles are drawn (the size 0 is not), the second's area a quarter of the first's: half its radius
        QVector<double> radii;
        QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("<(?:circle|ellipse)[^>]*?\\sr[x]?=\"([0-9.]+)\"")).globalMatch(QString::fromUtf8(svg));
        while (it.hasNext()) radii << it.next().captured(1).toDouble();
        QCOMPARE(int(radii.size()), 2);
        std::sort(radii.begin(), radii.end());
        QVERIFY2(std::abs(radii[0] / radii[1] - 0.5) < 0.02, qPrintable(QString::number(radii[0] / radii[1])));
        // and they stand at their x (the first domain) and y (the second): the two are 30 apart across and 1 apart up, so they are spread across much more than up
        QVector<QPointF> centers;
        QRegularExpressionMatchIterator at = QRegularExpression(QStringLiteral("<(?:circle|ellipse)[^>]*?\\scx=\"([-0-9.]+)\"[^>]*?\\scy=\"([-0-9.]+)\"")).globalMatch(QString::fromUtf8(svg));
        while (at.hasNext()) {
            const QRegularExpressionMatch m = at.next();
            centers << QPointF(m.captured(1).toDouble(), m.captured(2).toDouble());
        }
        QCOMPARE(int(centers.size()), 2);
        QVERIFY2(std::abs(centers[0].x() - centers[1].x()) > 2 * std::abs(centers[0].y() - centers[1].y()), qPrintable(QString("%1,%2 and %3,%4").arg(centers[0].x()).arg(centers[0].y()).arg(centers[1].x()).arg(centers[1].y())));
    }

    // A series that has no color of its own takes the next of the palette, as a slice of a pie does; it isn't black.
    void odpChartSeriesWithoutColorTakeThePalette()
    {
        const QByteArray chart = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("a"), QStringLiteral("b")}, {{1, 2}, {2, 3}, {3, 1}});
        QString err;
        auto d = deck::importOdp(odptest::chartDeck(chart, {QSizeF(300, 200)}), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray svg = chartPictures(*d).value(0);
        QVERIFY(!svg.isEmpty());
        QVERIFY2(svg.contains("fill=\"#004586\"") && svg.contains("fill=\"#ff420e\"") && svg.contains("fill=\"#ffd320\""), qPrintable(QString::fromUtf8(svg.left(1500))));
        QVERIFY2(!svg.contains("<g fill=\"#000000\""), "a series is drawn black");
        // A series with a color of its own keeps it.
        const QByteArray own = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("a"), QStringLiteral("b")}, {{1, 2}, {2, 3}},
                                                    QStringLiteral("<style:style style:name=\"ch2\" style:family=\"chart\"><style:graphic-properties draw:fill-color=\"#123456\"/></style:style>"));
        QString withStyle = QString::fromUtf8(own);
        withStyle.replace(QStringLiteral("chart:class=\"chart:bar\" >"), QStringLiteral("chart:class=\"chart:bar\" chart:style-name=\"ch2\">"));
        d = deck::importOdp(odptest::chartDeck(withStyle.toUtf8(), {QSizeF(300, 200)}), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray two = chartPictures(*d).value(0);
        QVERIFY(two.contains("fill=\"#123456\""));
        QVERIFY(!two.contains("<g fill=\"#000000\""));
    }

    // A data point's own border in a chart object is read through the shared point reader, so the picture draws it; the same chart without it does not.
    void odpChartPointBorderIsReadAndDrawn()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"dp1\" style:family=\"chart\"><style:graphic-properties draw:stroke=\"solid\" svg:stroke-width=\"0.2cm\" svg:stroke-color=\"#ab12cd\"/><style:chart-properties chart:pie-offset=\"20\"/></style:style>");
        auto picture = [&](const QString &points) {
            const QByteArray chart = odptest::chartContent(QStringLiteral("chart:pie"), {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}, {{1, 2, 3}}, styles, QString(), QString(), points);
            QString err;
            auto d = deck::importOdp(odptest::chartDeck(chart, {QSizeF(300, 200)}), &err);
            if (!d) qWarning("%s", qPrintable(err));
            return d ? chartPictures(*d).value(0) : QByteArray();
        };
        const QByteArray with = picture(QStringLiteral("<chart:data-point chart:repeated=\"1\"/><chart:data-point chart:style-name=\"dp1\"/>"));
        QVERIFY(!with.isEmpty());
        QVERIFY2(with.contains("#ab12cd"), qPrintable(QString::fromUtf8(with.left(1500))));
        const QByteArray without = picture(QStringLiteral("<chart:data-point chart:repeated=\"2\"/>"));
        QVERIFY(!without.isEmpty());
        QVERIFY(!without.contains("#ab12cd"));
    }

    // A chart object that frames name again and again is read and drawn once for each size, and a presentation draws only so many.
    void odpChartFramesShareTheirDrawingAndAreLimited()
    {
        const QByteArray chart = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("a"), QStringLiteral("b")}, {{1, 2}});
        QString err;
        QStringList notes;
        // The same frame 500 times: one drawing, and every frame has its picture.
        auto d = deck::importOdp(odptest::chartDeck(chart, QVector<QSizeF>(500, QSizeF(300, 8))), &err, &notes);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(chartPictures(*d).size(), 500);
        QCOMPARE(d->images.size(), 1);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("300")) == false, qPrintable(notes.join(QLatin1Char('|'))));
        // A thousand sizes: the first 300 are drawn, the rest left out, with a note.
        QVector<QSizeF> sizes;
        for (int i = 0; i < 1000; ++i) sizes << QSizeF(300 + i, 8);
        notes.clear();
        d = deck::importOdp(odptest::chartDeck(chart, sizes), &err, &notes);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(chartPictures(*d).size(), 300);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("300")), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // A chart object that can't be drawn counts against the presentation's limit like one that can, and is read once, not once for each size.
    void odpBrokenChartsAreCountedAndReadOnce()
    {
        QString err;
        QStringList notes;
        // Four hundred different broken objects (a hundred to a slide): the limit stops them, with its note.
        QString pages;
        QMap<QString, QByteArray> parts;
        for (int p = 0; p < 4; ++p) {
            QString frames;
            for (int i = p * 100; i < p * 100 + 100; ++i) {
                frames += QStringLiteral("<draw:frame draw:style-name=\"gr5\" draw:layer=\"layout\" svg:width=\"3cm\" svg:height=\"3cm\" svg:x=\"1cm\" svg:y=\"1cm\"><draw:object xlink:href=\"./Object %1\"/><draw:image xlink:href=\"./ObjectReplacements/Object %1\"/></draw:frame>").arg(i);
                parts.insert(QStringLiteral("Object %1/content.xml").arg(i), QByteArray("<office:document-content/>"));
                parts.insert(QStringLiteral("ObjectReplacements/Object %1").arg(i), QByteArray("VCLMTF\1\0 a metafile of the producer's own"));
            }
            pages += QStringLiteral("<draw:page draw:name=\"p%1\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">").arg(p) + frames + QStringLiteral("</draw:page>");
        }
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), pages), odptest::odpStyles(), parts), &err, &notes);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("Only the first 300 charts")), qPrintable(notes.join(QLatin1Char('|'))));
        // One broken object in a thousand sizes is one failure, not a thousand: the limit isn't reached.
        QVector<QSizeF> sizes;
        for (int i = 0; i < 1000; ++i) sizes << QSizeF(300 + i, 8);
        notes.clear();
        d = deck::importOdp(odptest::chartDeck(QByteArray("<office:document-content/>"), sizes), &err, &notes);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(!notes.join(QLatin1Char('|')).contains(QStringLiteral("Only the first")), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // A chart with more points than a picture can show is drawn from some of them, and the file's notes say so.
    void odpChartWithMorePointsThanAPictureCanShowSaysSo()
    {
        QStringList names;
        QVector<double> values;
        for (int i = 0; i < 6000; ++i) {
            names << QStringLiteral("r%1").arg(i);
            values << i % 70;
        }
        QString err;
        QStringList notes;
        auto d = deck::importOdp(odptest::chartDeck(odptest::chartContent(QStringLiteral("chart:line"), names, {values}), {QSizeF(400, 300)}), &err, &notes);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(notes.join(QLatin1Char('|')).contains(QStringLiteral("more points")));
        QCOMPARE(chartPictures(*d).size(), 1);
        notes.clear();
        d = deck::importOdp(odptest::chartDeck(odptest::chartContent(QStringLiteral("chart:line"), names.mid(0, 50), {values.mid(0, 50)}), {QSizeF(400, 300)}), &err, &notes);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(!notes.join(QLatin1Char('|')).contains(QStringLiteral("more points")), qPrintable(notes.join(QLatin1Char('|'))));
    }

    // A frame is drawn no larger than a slide can be, however large the file says it is.
    void odpChartFrameSizeIsClamped()
    {
        const QByteArray chart = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("a"), QStringLiteral("b")}, {{1, 2}});
        QString err;
        auto d = deck::importOdp(odptest::chartDeck(chart, {QSizeF(900000, 900000)}), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray svg = chartPictures(*d).value(0);
        QVERIFY2(svg.contains("viewBox=\"0 0 4032 4032\""), qPrintable(QString::fromUtf8(svg.left(400))));
    }

    // A font name in a chart's style, with the characters an SVG attribute can't hold, doesn't make the chart vanish.
    void odpChartFontNameCannotBreakTheChart()
    {
        const QByteArray chart = odptest::chartContent(QStringLiteral("chart:bar"), {QStringLiteral("a"), QStringLiteral("b")}, {{1, 2}},
                                                       QStringLiteral("<style:style style:name=\"axs\" style:family=\"chart\"><style:text-properties fo:font-family=\"A&lt;B&amp;C&gt;D\" fo:font-size=\"10pt\"/></style:style>"),
                                                       QString(), QString(), QString(), QString(),
                                                       QStringLiteral("<chart:axis chart:dimension=\"x\" chart:name=\"primary-x\" chart:style-name=\"axs\"><chart:categories table:cell-range-address=\"local-table.$A$2:.$A$3\"/></chart:axis>"
                                                                      "<chart:axis chart:dimension=\"y\" chart:name=\"primary-y\"/>"));
        QString err;
        auto d = deck::importOdp(odptest::chartDeck(chart, {QSizeF(300, 200)}), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray svg = chartPictures(*d).value(0);
        QVERIFY(!svg.isEmpty());
        QXmlStreamReader xml(svg);
        while (!xml.atEnd()) xml.readNext();
        QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
        QVERIFY(textsOf(svg).contains(QStringLiteral("a")));
    }

    // A chart with more points than a picture can show is drawn from some of them, and the file's notes say so.
    void pptxChartWithMorePointsThanAPictureCanShowSaysSo()
    {
        auto withPoints = [](int n) {
            QString points;
            for (int i = 0; i < n; ++i) points += QStringLiteral("<c:pt idx=\"%1\"><c:v>%2</c:v></c:pt>").arg(i).arg(i % 90);
            Parts p = chartPptx();
            p.data["/ppt/charts/chart1.xml"].xml = (QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" "
                "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><c:chart><c:autoTitleDeleted val=\"1\"/>"
                "<c:plotArea><c:layout/><c:lineChart><c:grouping val=\"standard\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/><c:val><c:numRef><c:f>Sheet1!$B$2</c:f><c:numCache><c:formatCode>General</c:formatCode>"
                "<c:ptCount val=\"%1\"/>%2</c:numCache></c:numRef></c:val></c:ser><c:marker val=\"0\"/><c:axId val=\"1\"/><c:axId val=\"2\"/></c:lineChart>"
                "<c:catAx><c:axId val=\"1\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"b\"/><c:crossAx val=\"2\"/></c:catAx>"
                "<c:valAx><c:axId val=\"2\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"l\"/><c:crossAx val=\"1\"/></c:valAx></c:plotArea></c:chart>"
                "<c:externalData r:id=\"rId1\"><c:autoUpdate val=\"0\"/></c:externalData><c:userShapes r:id=\"rId2\"/></c:chartSpace>")
                                                         .arg(n).arg(points)).toUtf8();
            return pack(p);
        };
        QString err;
        auto d = deck::importPresentation(withPoints(9000), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(chartPicture(*d, *d->pages[0]));
        QVERIFY2(err.contains(QStringLiteral("Chart 8")) && err.contains(QStringLiteral("more points")), qPrintable(err));
        err.clear();
        d = deck::importPresentation(withPoints(90), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(!err.contains(QStringLiteral("more points")), qPrintable(err));
    }

    // A chart frame of a slide is drawn no larger than a slide can be.
    void pptxChartFrameSizeIsClamped()
    {
        Parts p = chartPptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        QVERIFY(xml.contains(QStringLiteral("<a:ext cx=\"3657600\" cy=\"2743200\"/>")));
        xml.replace(QStringLiteral("<a:ext cx=\"3657600\" cy=\"2743200\"/>"), QStringLiteral("<a:ext cx=\"9000000000000\" cy=\"700000000000\"/>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        const auto *pic = chartPicture(*d, *d->pages[0]);
        QVERIFY(pic);
        QCOMPARE(pic->rect.size(), QSizeF(4032, 4032));
        QCOMPARE(pic->imgRect, QRectF(0, 0, 4032, 4032));
        const QByteArray svg = d->images.value(pic->imageId).bytes;
        QVERIFY2(svg.contains("viewBox=\"0 0 4032 4032\""), qPrintable(QString::fromUtf8(svg.left(400))));
    }

    // A presentation saved with no slides (a template can be, and so can a
    // script's empty one) opens with one blank Title Slide, as a new one
    // starts, rather than as a window with nothing to show.
    void emptyPresentationsOpenWithASlide()
    {
        QString err;
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(deck::exportPresentation(*deck::newPresentation()), zip, &err));
        QString pres = QString::fromUtf8(zip.value(QStringLiteral("ppt/presentation.xml")));
        pres.replace(QRegularExpression(QStringLiteral("<p:sldIdLst>.*</p:sldIdLst>")), QString());
        QVERIFY(!pres.contains(QLatin1String("sldId")));
        zip[QStringLiteral("ppt/presentation.xml")] = pres.toUtf8();
        ZipWriter z;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) z.add(it.key(), it.value(), true);
        auto pptx = deck::importPresentation(z.finish(), &err);
        QVERIFY2(pptx, qPrintable(err));
        QCOMPARE(pptx->pages.size(), 1);
        QCOMPARE(deck::layoutType(*pptx->masterFor(*pptx->pages[0])), QStringLiteral("title"));
        // An .odp with no pages, the same.
        auto odp = deck::importOdp(odptest::odpZip(odptest::odpContent(QString(), QString())), &err);
        QVERIFY2(odp, qPrintable(err));
        QCOMPARE(odp->pages.size(), 1);
    }

    // Damaged and hostile files are refused, or read as far as they go, and say why.
    void odpSurvivesHostileFiles()
    {
        QString err;
        QStringList skipped;
        QVERIFY(!deck::importOdp(QByteArray("this is not a package"), &err));
        QVERIFY(!err.isEmpty());
        err.clear();
        QVERIFY(!deck::importOdp(QByteArray(), &err));
        QVERIFY(!err.isEmpty());
        // A package with no presentation in it, with parts that aren't XML, and with the wrong root.
        err.clear();
        QVERIFY(!deck::importOdp(odptest::odpZip(odptest::sampleContent(), QString::fromLatin1("<<< not xml")), &err));
        QVERIFY(!err.isEmpty());
        err.clear();
        QVERIFY(!deck::importOdp(odptest::odpZip(QString::fromLatin1("<<< not xml")), &err));
        QVERIFY(!err.isEmpty());
        err.clear();
        QVERIFY(!deck::importOdp(odptest::odpZip(QStringLiteral("<a/>")), &err));
        QVERIFY(!err.isEmpty());
        err.clear();
        QVERIFY(!deck::importOdp(odptest::odpZip(odptest::sampleContent(), odptest::odpStyles().replace(QStringLiteral("<style:master-page"), QStringLiteral("<style:no-page"))
                                                                       .replace(QStringLiteral("</style:master-page>"), QStringLiteral("</style:no-page>"))), &err));
        QVERIFY(!err.isEmpty());
        // A DOCTYPE (an entity it could define) is refused.
        err.clear();
        QString doctype = odptest::sampleContent();
        doctype.insert(doctype.indexOf(QLatin1String("<office:document-content")), QStringLiteral("<!DOCTYPE x [<!ENTITY e \"boom\">]>"));
        QVERIFY(!deck::importOdp(odptest::odpZip(doctype), &err));
        QVERIFY(!err.isEmpty());
        // A presentation protected with a password is told apart from damage.
        err.clear();
        const QString encrypted = QStringLiteral("<?xml version=\"1.0\"?><manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\">"
                                                 "<manifest:file-entry manifest:full-path=\"content.xml\"><manifest:encryption-data manifest:checksum-type=\"x\"/></manifest:file-entry></manifest:manifest>");
        QVERIFY(!deck::importOdp(odptest::odpZip(odptest::sampleContent(), odptest::odpStyles(), {}, "application/vnd.oasis.opendocument.presentation", encrypted), &err));
        QVERIFY2(err.contains(QStringLiteral("password")), qPrintable(err));
        // A part named to climb out of the package is left out, and the rest opens.
        err.clear();
        QVERIFY2(deck::importOdp(odptest::odpZip(odptest::sampleContent(), odptest::odpStyles(), {{QStringLiteral("../evil.xml"), "x"}}), &err), qPrintable(err));
        // A slide whose master page isn't there stands on the first one.
        {
            QString content = odptest::sampleContent();
            content.replace(QStringLiteral("draw:name=\"page1\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\""), QStringLiteral("draw:name=\"page1\" draw:style-name=\"dp1\" draw:master-page-name=\"Gone\""));
            err.clear();
            auto d = deck::importOdp(odptest::odpZip(content), &err, &skipped);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(d->pages.size()), 4);
        }
        // Pictures that aren't in the package, or aren't pictures, leave their frames out, with a note.
        {
            err.clear();
            auto d = deck::importOdp(odptest::odpZip(odptest::sampleContent(), odptest::odpStyles(), {}), &err, &skipped);
            QVERIFY(d);
            QVERIFY(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("Pictures")));
            auto garbage = deck::importOdp(odptest::odpZip(odptest::sampleContent(), odptest::odpStyles(), {{QStringLiteral("Pictures/a.png"), "not a picture at all"}}), &err, &skipped);
            QVERIFY(garbage);
            QVERIFY(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("Pictures")));
        }
        // Huge counts: a table of a billion repeated columns and rows is cut to what a table is kept to, and so are the slides.
        {
            QString pages = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\"><draw:frame svg:width=\"10cm\" svg:height=\"5cm\" svg:x=\"1cm\" svg:y=\"1cm\">"
                                           "<table:table><table:table-column table:number-columns-repeated=\"1000000000\"/><table:table-row table:number-rows-repeated=\"1000000000\">"
                                           "<table:table-cell table:number-columns-repeated=\"1000000000\"><text:p>x</text:p></table:table-cell></table:table-row></table:table></draw:frame></draw:page>");
            err.clear();
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), pages)), &err, &skipped);
            // 256 columns and 256 rows are more than a table holds of cells here: its first 39 rows (of 9,984 cells) are kept, with the notes.
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(d->pages.size()), 1);
            QCOMPARE(int(d->pages[0]->items.size()), 1);
            QCOMPARE(d->pages[0]->items[0]->type(), ItemType::Table);
            QCOMPARE(static_cast<const TableItem *>(d->pages[0]->items[0].get())->rows, 39);
            QCOMPARE(static_cast<const TableItem *>(d->pages[0]->items[0].get())->cols, 256);
            QVERIFY(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("256 rows and columns")) && skipped.join(QLatin1Char('\n')).contains(QStringLiteral("10,000 cells")));
            QString many;
            for (int i = 0; i < 10001; ++i) many += QStringLiteral("<draw:page draw:name=\"p%1\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\"/>").arg(i);
            err.clear();
            d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), many)), &err, &skipped);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(d->pages.size()), 10000);
            QVERIFY(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("10,000")));
        }
        // Deep nesting: groups inside groups, and lists inside lists, are cut at a depth, and XML nested too deeply is refused.
        {
            QString groups, lists;
            for (int i = 0; i < 200; ++i) groups += QStringLiteral("<draw:g>");
            groups += QStringLiteral("<draw:rect svg:width=\"1cm\" svg:height=\"1cm\" svg:x=\"0cm\" svg:y=\"0cm\"/>");
            for (int i = 0; i < 200; ++i) groups += QStringLiteral("</draw:g>");
            for (int i = 0; i < 100; ++i) lists += QStringLiteral("<text:list><text:list-item>");
            lists += QStringLiteral("<text:p>deep</text:p>");
            for (int i = 0; i < 100; ++i) lists += QStringLiteral("</text:list-item></text:list>");
            const QString page = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">%1<draw:frame svg:width=\"10cm\" svg:height=\"5cm\" svg:x=\"1cm\" svg:y=\"1cm\">"
                                                "<draw:text-box>%2</draw:text-box></draw:frame></draw:page>");
            std::unique_ptr<Document> d;
            const qint64 elements = deck::odpImportWorkForTest().elementsRead;
            d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page.arg(groups, lists))), &err, &skipped);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(d->pages.size()), 1);
            // Counted: the groups are followed down to the limit of nesting and no further (73 elements read, where 200 groups and 100 lists are 300).
            QVERIFY2(deck::odpImportWorkForTest().elementsRead - elements <= 150, qPrintable(QString::number(deck::odpImportWorkForTest().elementsRead - elements)));
            QString deeper;
            for (int i = 0; i < 300; ++i) deeper += QStringLiteral("<draw:g>");
            for (int i = 0; i < 300; ++i) deeper += QStringLiteral("</draw:g>");
            err.clear();
            QVERIFY(!deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page.arg(deeper, QString()))), &err));
            QVERIFY(!err.isEmpty());
        }
        // Equations that refer to themselves, huge numbers, and a transform that isn't one are harmless.
        {
            const QString shape = QStringLiteral("<draw:custom-shape draw:style-name=\"gr2\" svg:width=\"1e30cm\" svg:height=\"5cm\" svg:x=\"-1e30cm\" svg:y=\"1cm\" draw:transform=\"rotate (nan) translate (inf 1cm) matrix (1)\">"
                                                 "<draw:enhanced-geometry draw:type=\"nothing\" svg:viewBox=\"0 0 21600 21600\" draw:enhanced-path=\"M ?f0 ?f1 L 1e300 ?f0 ?f1 ?f1 Z N\">"
                                                 "<draw:equation draw:name=\"f0\" draw:formula=\"?f1+1\"/><draw:equation draw:name=\"f1\" draw:formula=\"?f0*?f0/0\"/></draw:enhanced-geometry></draw:custom-shape>");
            const QString page = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + shape + QStringLiteral("</draw:page>");
            err.clear();
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page)), &err, &skipped);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(d->pages.size()), 1);
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = d.get();
            ctx.cache = &cache;
            QVERIFY(!Renderer::renderToImage(ctx, 0, 0.1).isNull());
        }
        // Styles whose parents run in a circle, and a master page that names itself.
        {
            QString styles = odptest::odpStyles();
            styles.replace(QStringLiteral("<style:style style:name=\"Default-outline2\" style:family=\"presentation\" style:parent-style-name=\"Default-outline1\">"),
                           QStringLiteral("<style:style style:name=\"Default-outline2\" style:family=\"presentation\" style:parent-style-name=\"Default-outline2\">"));
            err.clear();
            auto d = deck::importOdp(odptest::odpZip(odptest::sampleContent(), styles), &err);
            QVERIFY2(d, qPrintable(err));
            QCOMPARE(int(d->pages.size()), 4);
        }
        // Damage anywhere in the package: refused, or read as far as it goes, with the reason; never a crash.
        {
            const QByteArray good = odptest::sampleOdp();
            quint32 seed = 12345;
            auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed; };
            int opened = 0;
            for (int round = 0; round < 150; ++round) {
                QByteArray bad = good;
                const int hits = 1 + int(next() % 5);
                for (int i = 0; i < hits; ++i) bad[int((next() >> 8) % quint32(bad.size()))] = char(next() >> 16);
                if (round % 9 == 0) bad.truncate(int((next() >> 8) % quint32(bad.size())));
                err.clear();
                if (auto d = deck::importOdp(bad, &err)) ++opened;
                else QVERIFY(!err.isEmpty());
            }
            QVERIFY(opened > 0);
        }
    }

    // ---- Saving open document presentations (.odp, .otp) ----

    // What the writer makes is an open document package of the standard form: the type stored first, a manifest that lists every part with its
    // media type, parts that are well formed XML in the standard's namespaces, and the program's name and version in the metadata.
    void odpWriterMakesAPackageOfTheStandardForm()
    {
        auto d = deck::newPresentation();
        d->props.title = QStringLiteral("Quarterly <results> & plans");
        d->props.author = QStringLiteral("Pat Doe");
        d->props.keywords = QStringLiteral("sales, plan");
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY(skipped.isEmpty());
        // The first entry is "mimetype", stored (method 0), and holds the type.
        QVERIFY(deck::looksLikeOpenDocument(bytes.left(128)));
        QCOMPARE(int(uchar(bytes[8])), 0);
        QMap<QString, QByteArray> zip;
        QVERIFY2(readZip(bytes, zip, &err), qPrintable(err));
        QCOMPARE(QString::fromUtf8(zip.value(QStringLiteral("mimetype"))), QStringLiteral("application/vnd.oasis.opendocument.presentation"));
        auto parse = [&](const QString &name, QDomDocument *dom) {
            QString why;
            const bool ok = office::parseXml(zip.value(name), dom, &why);
            if (!ok) qWarning("%s: %s", qPrintable(name), qPrintable(why));
            return ok;
        };
        const QString officeNs = QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:office:1.0");
        QDomDocument content, styles, meta, manifest;
        QVERIFY(parse(QStringLiteral("content.xml"), &content));
        QVERIFY(parse(QStringLiteral("styles.xml"), &styles));
        QVERIFY(parse(QStringLiteral("meta.xml"), &meta));
        QVERIFY(parse(QStringLiteral("META-INF/manifest.xml"), &manifest));
        QCOMPARE(content.documentElement().namespaceURI(), officeNs);
        QCOMPARE(content.documentElement().localName(), QStringLiteral("document-content"));
        QCOMPARE(content.documentElement().attributeNS(officeNs, QStringLiteral("version")), QStringLiteral("1.3"));
        QCOMPARE(styles.documentElement().localName(), QStringLiteral("document-styles"));
        QCOMPARE(styles.documentElement().attributeNS(officeNs, QStringLiteral("version")), QStringLiteral("1.3"));
        QCOMPARE(meta.documentElement().localName(), QStringLiteral("document-meta"));
        // The body is a presentation with a page for each slide; the styles have the master pages and the page size.
        QCOMPARE(int(odptest::byName(content, "draw:page").size()), 1);
        QVERIFY(odptest::byName(styles, "style:master-page").size() >= 1);
        QVERIFY(odptest::byName(styles, "style:page-layout-properties").size() >= 1);
        // The manifest lists every part but the type and itself, with a media type.
        const QString manifestNs = QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:manifest:1.0");
        QCOMPARE(manifest.documentElement().namespaceURI(), manifestNs);
        QHash<QString, QString> listed;
        const QDomNodeList entries = manifest.documentElement().elementsByTagNameNS(manifestNs, QStringLiteral("file-entry"));
        for (int i = 0; i < entries.size(); ++i) {
            const QDomElement e = entries.item(i).toElement();
            listed.insert(e.attributeNS(manifestNs, QStringLiteral("full-path")), e.attributeNS(manifestNs, QStringLiteral("media-type")));
        }
        QCOMPARE(listed.value(QStringLiteral("/")), QStringLiteral("application/vnd.oasis.opendocument.presentation"));
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) {
            if (it.key() == QLatin1String("mimetype") || it.key() == QLatin1String("META-INF/manifest.xml")) continue;
            QVERIFY2(listed.contains(it.key()), qPrintable(it.key()));
            QVERIFY2(!listed.value(it.key()).isEmpty(), qPrintable(it.key()));
        }
        QCOMPARE(listed.value(QStringLiteral("content.xml")), QStringLiteral("text/xml"));
        QCOMPARE(listed.value(QStringLiteral("styles.xml")), QStringLiteral("text/xml"));
        QCOMPARE(listed.value(QStringLiteral("meta.xml")), QStringLiteral("text/xml"));
        // The metadata names the program and its version, and holds what the presentation says of itself.
        const QString metaText = QString::fromUtf8(zip.value(QStringLiteral("meta.xml")));
        QVERIFY2(metaText.contains(QStringLiteral("<meta:generator>JeffDeck/") + jp::versionText() + QStringLiteral("</meta:generator>")), qPrintable(metaText));
        QVERIFY(metaText.contains(QStringLiteral("<dc:title>Quarterly &lt;results&gt; &amp; plans</dc:title>")));
        QVERIFY(metaText.contains(QStringLiteral("<meta:initial-creator>Pat Doe</meta:initial-creator>")));
        QCOMPARE(int(odptest::byName(meta, "meta:keyword").size()), 2);
        // It reads back with what it said.
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->props.title, d->props.title);
        QCOMPARE(back->props.author, QStringLiteral("Pat Doe"));
        // A template differs in its type, and is read as a presentation.
        const QByteArray tmpl = deck::exportOdp(*d, true, &err);
        QVERIFY(!tmpl.isEmpty());
        QVERIFY(deck::looksLikeOpenDocument(tmpl.left(128)));
        QMap<QString, QByteArray> tz;
        QVERIFY(readZip(tmpl, tz, &err));
        QCOMPARE(QString::fromUtf8(tz.value(QStringLiteral("mimetype"))), QStringLiteral("application/vnd.oasis.opendocument.presentation-template"));
        QVERIFY(deck::importOdp(tmpl, &err));
        // A presentation with no slide can't be written.
        auto none = deck::newPresentation();
        none->pages.clear();
        QVERIFY(deck::exportOdp(*none, false, &err).isEmpty());
        QVERIFY(!err.isEmpty());
    }

    // The file's endings say how it is saved: .odp and .otp as open documents, the others as before; and the old binary endings are not written.
    void savingGoesByTheEndingOfTheFileName()
    {
        QCOMPARE(int(deck::formatOfFileName(QStringLiteral("a.odp"))), int(deck::FileFormat::Odp));
        QCOMPARE(int(deck::formatOfFileName(QStringLiteral("a.OTP"))), int(deck::FileFormat::Odp));
        QCOMPARE(int(deck::formatOfFileName(QStringLiteral("a.pptx"))), int(deck::FileFormat::Pptx));
        QCOMPARE(int(deck::formatOfFileName(QStringLiteral("a.ppt"))), int(deck::FileFormat::Pptx));
        QCOMPARE(int(deck::presentationKindOf(QStringLiteral("a.otp"))), int(deck::PresentationKind::Template));
        QCOMPARE(int(deck::presentationKindOf(QStringLiteral("a.potx"))), int(deck::PresentationKind::Template));
        QCOMPARE(int(deck::presentationKindOf(QStringLiteral("a.odp"))), int(deck::PresentationKind::Presentation));
        QCOMPARE(int(deck::presentationKindOf(QStringLiteral("a.ppsx"))), int(deck::PresentationKind::Show));
        for (const char *ending : {"pptx", "potx", "ppsx", "odp", "otp"}) QVERIFY(deck::isWrittenEnding(QStringLiteral("a.") + QLatin1String(ending)));
        for (const char *ending : {"ppt", "pps", "pot", "odt", "txt"}) QVERIFY(!deck::isWrittenEnding(QStringLiteral("a.") + QLatin1String(ending)));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = deck::newPresentation();
        QString err;
        const QString odp = dir.filePath(QStringLiteral("talk.odp")), otp = dir.filePath(QStringLiteral("design.otp")), pptx = dir.filePath(QStringLiteral("talk.pptx"));
        QVERIFY2(deck::saveAnyPresentationFile(*d, odp, &err), qPrintable(err));
        QVERIFY2(deck::saveAnyPresentationFile(*d, otp, &err), qPrintable(err));
        QVERIFY2(deck::saveAnyPresentationFile(*d, pptx, &err), qPrintable(err));
        QVERIFY(deck::looksLikeOpenDocument(fileBytes(odp).left(128)));
        QVERIFY(deck::looksLikeOpenDocument(fileBytes(otp).left(128)));
        QVERIFY(!deck::looksLikeOpenDocument(fileBytes(pptx).left(128)));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(fileBytes(otp), zip, &err));
        QVERIFY(zip.value(QStringLiteral("mimetype")).endsWith("presentation-template"));
        QVERIFY(deck::importAnyPresentationFile(odp, &err));
        // A save that can't be done leaves the old file whole.
        const QByteArray before = fileBytes(odp);
        QVERIFY(!deck::saveAnyPresentationFile(*d, dir.filePath(QStringLiteral("missing/talk.odp")), &err));
        QVERIFY(!err.isEmpty());
        QVERIFY(!deck::saveAnyPresentationFile(*d, QString(), &err));
        QCOMPARE(fileBytes(odp), before);
    }

    // A presentation read from an .odp, written, and read again is the same slides: the sample presentation (a title with a link-less
    // run of its own, an outline of two levels, a numbered list, links, a picture cropped and mirrored, shapes with fills and arrows, a
    // line, a group, a table with merged cells, a turned rectangle, charts as pictures, a picture fill, a transition, the footer, and a
    // hidden slide on a background of its own) comes back with every object where it was, with its text, fill, line, and picture.
    void odpWrittenAndReadAgainIsTheSamePresentation()
    {
        QString err;
        auto first = deck::importOdp(odptest::sampleOdp(), &err);
        QVERIFY2(first, qPrintable(err));
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*first, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto second = deck::importOdp(bytes, &err);
        QVERIFY2(second, qPrintable(err));
        const QString difference = odptest::odpDifference(*first, *second);
        QVERIFY2(difference.isEmpty(), qPrintable(difference));
        // It is the same the second time round too: nothing is lost by writing what was written.
        const QByteArray again = deck::exportOdp(*second, false, &err);
        auto third = deck::importOdp(again, &err);
        QVERIFY2(third, qPrintable(err));
        QVERIFY2(odptest::odpDifference(*second, *third).isEmpty(), qPrintable(odptest::odpDifference(*second, *third)));
        // The footer of the third slide (a footer text, the number) is the page's own setting and a declaration, not an object of the slide.
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QVERIFY(content.contains(QStringLiteral("<presentation:footer-decl presentation:name=\"ftr1\">Confidential</presentation:footer-decl>")));
        QVERIFY(content.contains(QStringLiteral("presentation:use-footer-name=\"ftr1\"")));
        QVERIFY(content.contains(QStringLiteral("presentation:display-page-number=\"true\"")));
        // The pictures are in the file once each, under Pictures/, with their media type in the manifest.
        int pictureParts = 0;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) pictureParts += it.key().startsWith(QLatin1String("Pictures/"));
        QVERIFY(pictureParts >= 1);
        QVERIFY(zip.value(QStringLiteral("META-INF/manifest.xml")).contains("media-type=\"image/png\""));
    }

    // A presentation built here keeps what it says through an .odp: its text with the formatting of each run (a face, a size, bold,
    // italic, underline, a color, superscript), the paragraphs' alignment, bullets and numbers with their levels, the slide's
    // look (fill, outline, dash, arrows, shadow), and its pictures, and renders the same as it did.
    void odpKeepsTextAndLooksOfAPresentationBuiltHere()
    {
        auto d = deck::newPresentation();
        const int second = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        Page &slide = *d->pages[second];
        TextItem *title = nullptr, *body = nullptr;
        for (const ItemPtr &it : slide.items) {
            if (deck::placeholderType(*it) == QLatin1String("title")) title = static_cast<TextItem *>(it.get());
            else if (deck::placeholderType(*it) == QLatin1String("obj")) body = static_cast<TextItem *>(it.get());
        }
        QVERIFY(title && body);
        d->storyDoc(title->storyId)->setPlainText(QStringLiteral("Plans & <numbers>"));
        QTextDocument *sd = d->storyDoc(body->storyId);
        sd->clear();
        QTextCursor c(sd);
        QTextCharFormat bold;
        bold.setFontFamilies({QStringLiteral("Arial")});
        bold.setFontPointSize(24);
        bold.setFontWeight(QFont::Bold);
        bold.setProperty(tp::ColorRefP, ColorRef::rgb(QColor(0x33, 0x66, 0x99)).toString());
        QTextCharFormat plain = bold;
        plain.setFontWeight(QFont::Normal);
        plain.setProperty(tp::ColorRefP, ColorRef::rgb(QColor(0, 0, 0)).toString());
        QTextCharFormat fancy = plain;
        fancy.setFontItalic(true);
        fancy.setFontUnderline(true);
        fancy.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
        QTextBlockFormat level0;
        level0.setLeftMargin(27);
        level0.setTextIndent(-27);
        level0.setProperty(tp::ListLevel, 0);
        QTextListFormat bullets;
        bullets.setStyle(QTextListFormat::ListDisc);
        bullets.setProperty(tp::BulletChar, QStringLiteral("•"));
        c.setBlockFormat(level0);
        c.createList(bullets);
        c.insertText(QStringLiteral("First  point"), bold);
        QTextBlockFormat level1 = level0;
        level1.setLeftMargin(54);
        level1.setProperty(tp::ListLevel, 1);
        level1.setAlignment(Qt::AlignRight);
        c.insertBlock(level1);
        c.createList(bullets);
        c.insertText(QStringLiteral("Second "), plain);
        c.insertText(QStringLiteral("fancy"), fancy);
        QTextBlockFormat numbered = level0;
        c.insertBlock(numbered);
        QTextListFormat numbers;
        numbers.setStyle(QTextListFormat::ListDecimal);
        numbers.setNumberSuffix(QStringLiteral("."));
        c.createList(numbers);
        c.insertText(QStringLiteral("Numbered"), plain);
        QTextBlockFormat none;
        none.setTopMargin(6);
        c.insertBlock(none, plain);
        c.insertText(QStringLiteral("Plain\tpart"), plain);
        // A shape with the look: fill, dashed line with an arrow, and a shadow.
        auto shape = std::make_shared<ShapeItem>();
        shape->shape = QStringLiteral("roundRect");
        shape->adj = {0.2};
        shape->rect = QRectF(100, 380, 200, 80);
        shape->fill = Fill::solid(ColorRef::rgb(QColor(0xcc, 0x66, 0x00)), 0.25);
        shape->stroke = Stroke::line(ColorRef::rgb(QColor(0, 0x33, 0)), 3);
        shape->stroke.dash = Stroke::DashLine;
        shape->stroke.endArrow = Arrow::Triangle;
        shape->fx.shadow.on = true;
        shape->storyId = d->createStory(QStringLiteral("Shape text"));
        slide.items.push_back(shape);
        auto bar = std::make_shared<ShapeItem>();
        bar->shape = QStringLiteral("rect");
        bar->rect = QRectF(320, 380, 100, 60);
        bar->fill = Fill::gradient(ColorRef::rgb(QColor(255, 0, 0)), ColorRef::rgb(QColor(0, 0, 255)), 0);
        bar->rotation = 30;
        slide.items.push_back(bar);
        // A picture, cropped, mirrored, and brighter.
        auto picture = std::make_shared<PictureItem>();
        picture->imageId = d->addImage(odptest::png(60, 40, QColor(10, 160, 60)), QStringLiteral("png"));
        picture->rect = QRectF(450, 380, 90, 60);
        picture->imgRect = QRectF(-15, -10, 120, 80);
        picture->flipH = true;
        picture->brightness = 20;
        slide.items.push_back(picture);
        d->pages[second]->hidden = false;

        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 2);
        Page &page = *back->pages[1];
        QCOMPARE(textOf(*back, *page.items[0]), QStringLiteral("Plans & <numbers>"));
        const auto *bodyBack = static_cast<const TextItem *>(page.items[1].get());
        const QTextDocument *text = back->storyDoc(bodyBack->storyId);
        QCOMPARE(text->toPlainText(), sd->toPlainText());
        // The runs: bold blue Arial, then plain, then italic underlined superscript.
        QTextBlock b = text->begin();
        QCOMPARE(b.textList() != nullptr, true);
        QTextCharFormat cf = b.begin().fragment().charFormat();
        QCOMPARE(cf.fontPointSize(), 24.0);
        QVERIFY(cf.fontWeight() >= QFont::DemiBold);
        QCOMPARE(cf.fontFamilies().toStringList().value(0), QStringLiteral("Arial"));
        QCOMPARE(ColorRef::fromString(cf.stringProperty(tp::ColorRefP)).rgbValue().name(), QStringLiteral("#336699"));
        b = b.next();
        QVERIFY(b.textList() != nullptr);
        QCOMPARE(int(b.blockFormat().alignment() & Qt::AlignHorizontal_Mask), int(Qt::AlignRight));
        QCOMPARE(b.blockFormat().intProperty(tp::ListLevel), 1);
        auto it = b.begin();
        QVERIFY(it.fragment().charFormat().fontWeight() < QFont::DemiBold);
        ++it;
        QVERIFY(!it.atEnd());
        QVERIFY(it.fragment().charFormat().fontItalic());
        QVERIFY(it.fragment().charFormat().underlineStyle() != QTextCharFormat::NoUnderline);
        QCOMPARE(int(it.fragment().charFormat().verticalAlignment()), int(QTextCharFormat::AlignSuperScript));
        b = b.next();
        QVERIFY(b.textList() != nullptr);
        QCOMPARE(int(b.textList()->format().style()), int(QTextListFormat::ListDecimal));
        b = b.next();
        QVERIFY(b.textList() == nullptr);
        QCOMPARE(b.blockFormat().topMargin(), 6.0);
        QVERIFY(b.text().contains(QLatin1Char('\t')));
        // The shape's look.
        const auto *shapeBack = static_cast<const ShapeItem *>(page.items[2].get());
        QCOMPARE(shapeBack->shape, QStringLiteral("roundRect"));
        QVERIFY(std::abs(shapeBack->adj.value(0) - 0.2) < 0.01);
        QCOMPARE(shapeBack->fill.type, Fill::Solid);
        QCOMPARE(shapeBack->fill.color.rgbValue().name(), QStringLiteral("#cc6600"));
        QVERIFY(std::abs(shapeBack->fill.transparency - 0.25) < 0.01);
        QVERIFY(std::abs(shapeBack->stroke.width - 3) < 0.05);
        QCOMPARE(int(shapeBack->stroke.dash), int(Stroke::DashLine));
        QCOMPARE(int(shapeBack->stroke.endArrow), int(Arrow::Triangle));
        QVERIFY(shapeBack->fx.shadow.on);
        QCOMPARE(back->storyDoc(shapeBack->storyId)->toPlainText(), QStringLiteral("Shape text"));
        const auto *barBack = static_cast<const ShapeItem *>(page.items[3].get());
        QCOMPARE(barBack->fill.type, Fill::Gradient);
        QVERIFY(std::abs(barBack->rotation - 30) < 0.1);
        QVERIFY(barBack->rect.size().width() > 99.9 && barBack->rect.size().width() < 100.1);
        const auto *pictureBack = static_cast<const PictureItem *>(page.items[4].get());
        QCOMPARE(back->images.value(pictureBack->imageId).bytes, d->images.value(picture->imageId).bytes);
        QVERIFY(pictureBack->flipH);
        QVERIFY(std::abs(pictureBack->brightness - 20) < 1);
        QVERIFY(std::abs(pictureBack->imgRect.x() - (-15)) < 0.5 && std::abs(pictureBack->imgRect.width() - 120) < 0.5);
        // Drawn, the slide is the same: the mean difference of the two pictures is under a gray level.
        LayoutCache cacheA, cacheB;
        PaintContext ca, cb;
        ca.doc = d.get();
        ca.cache = &cacheA;
        ca.opt.output = true;
        cb.doc = back.get();
        cb.cache = &cacheB;
        cb.opt.output = true;
        const QImage ia = Renderer::renderToImage(ca, second, 1.0).convertToFormat(QImage::Format_Grayscale8), ib = Renderer::renderToImage(cb, 1, 1.0).convertToFormat(QImage::Format_Grayscale8);
        QCOMPARE(ia.size(), ib.size());
        qint64 total = 0;
        for (int y = 0; y < ia.height(); ++y)
            for (int x = 0; x < ia.width(); ++x) total += std::abs(int(ia.constScanLine(y)[x]) - int(ib.constScanLine(y)[x]));
        const double mean = double(total) / (ia.width() * ia.height());
        QVERIFY2(mean < 1.0, qPrintable(QString::number(mean)));
    }

    // Each transition JeffDeck has is written as the standard names it, and read back as the one it was (a cut, which the standard has
    // as a fade through black, and a reveal, which is an uncover, are read as those); how long it takes and when it moves on go with it.
    void odpTransitionsComeBackAsTheyWere()
    {
        auto d = deck::newPresentation();
        struct Case {
            const char *type, *dir;
            const char *readAs;
        };
        const Case cases[] = {{"fade", "l", "fade"},   {"push", "l", "push"},   {"push", "r", "push"},   {"push", "u", "push"},     {"push", "d", "push"},     {"wipe", "l", "wipe"},
                              {"wipe", "r", "wipe"},   {"wipe", "u", "wipe"},   {"wipe", "d", "wipe"},   {"split", "in", "split"},  {"split", "out", "split"}, {"cover", "u", "cover"},
                              {"cover", "r", "cover"}, {"uncover", "l", "uncover"}, {"uncover", "d", "uncover"}, {"zoom", "in", "zoom"}, {"zoom", "out", "zoom"}, {"cut", "l", "fade"},
                              {"reveal", "r", "uncover"}, {"none", "l", "none"}};
        // One slide for each case, after the first.
        for (size_t i = 0; i < std::size(cases); ++i) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        for (size_t i = 0; i < std::size(cases); ++i) {
            deck::Transition t;
            t.type = QString::fromLatin1(cases[i].type);
            t.dir = QString::fromLatin1(cases[i].dir);
            t.duration = i % 3 == 0 ? 0.4 : i % 3 == 1 ? 0.7 : 1.0;
            if (i % 4 == 1) {
                t.advanceAfter = 3.0;
                t.advanceOnClick = i % 8 == 1;
            }
            deck::setTransition(*d->pages[i + 1], t);
        }
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), int(d->pages.size()));
        for (size_t i = 0; i < std::size(cases); ++i) {
            const deck::Transition was = deck::transitionOf(*d->pages[i + 1]), now = deck::transitionOf(*back->pages[i + 1]);
            const QString what = QStringLiteral("%1 %2").arg(QLatin1String(cases[i].type), QLatin1String(cases[i].dir));
            QCOMPARE(now.type, QString::fromLatin1(cases[i].readAs));
            if (was.hasDirection() || was.hasInOut()) QVERIFY2(now.dir == was.dir, qPrintable(what + QLatin1String(" went ") + now.dir));
            QVERIFY2(std::abs(now.duration - was.duration) < 0.31, qPrintable(what));
            QCOMPARE(now.advanceAfter.has_value(), was.advanceAfter.has_value());
            if (was.advanceAfter) {
                QCOMPARE(*now.advanceAfter, *was.advanceAfter);
                QCOMPARE(now.advanceOnClick, was.advanceOnClick);
            }
        }
    }

    // The common effects come back as they were, with their direction or option: the standard's own name where it has one, and for plus, comb,
    // strips, newsflash, and flash the nearest effect beside our own type (random is the standard's "random").
    void odpCommonTransitionsComeBack()
    {
        struct Case {
            const char *type, *dir, *by, *readAs, *readBy, *readDir;
        };
        const Case cases[] = {{"dissolve", "l", "", "dissolve", "", ""},     {"blinds", "h", "", "blinds", "", "h"},       {"blinds", "v", "", "blinds", "", "v"},
                              {"checkerboard", "h", "", "checkerboard", "", "h"}, {"checkerboard", "v", "", "checkerboard", "", "v"}, {"randombars", "h", "", "randombars", "", "h"},
                              {"randombars", "v", "", "randombars", "", "v"}, {"circle", "l", "", "circle", "", ""},        {"diamond", "l", "", "diamond", "", ""},
                              {"wedge", "l", "", "wedge", "", ""},           {"wheel", "l", "1", "wheel", "1", ""},        {"wheel", "l", "2", "wheel", "2", ""},
                              {"wheel", "l", "3", "wheel", "3", ""},         {"wheel", "l", "4", "wheel", "4", ""},        {"wheel", "l", "8", "wheel", "8", ""},
                              {"shape", "l", "circle", "circle", "", ""},    {"shape", "l", "diamond", "diamond", "", ""}, {"plus", "l", "", "plus", "", ""},
                              {"comb", "v", "", "comb", "", "v"},            {"strips", "lu", "", "strips", "", "lu"},     {"newsflash", "l", "", "newsflash", "", ""},
                              {"flash", "l", "", "flash", "", ""},           {"random", "l", "", "random", "", ""},        {"shape", "l", "plus", "shape", "plus", ""}};
        auto d = deck::newPresentation();
        for (size_t i = 0; i < std::size(cases); ++i) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        for (size_t i = 0; i < std::size(cases); ++i) {
            deck::Transition t;
            t.type = QString::fromLatin1(cases[i].type);
            t.dir = QString::fromLatin1(cases[i].dir);
            if (*cases[i].by) t.by = QString::fromLatin1(cases[i].by);
            t.duration = 0.7;
            deck::setTransition(*d->pages[i + 1], t);
        }
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        for (size_t i = 0; i < std::size(cases); ++i) {
            const deck::Transition now = deck::transitionOf(*back->pages[i + 1]);
            const QString what = QStringLiteral("%1 %2 %3").arg(QLatin1String(cases[i].type), QLatin1String(cases[i].dir), QLatin1String(cases[i].by));
            QCOMPARE(now.type, QString::fromLatin1(cases[i].readAs));
            if (*cases[i].readBy) QVERIFY2(now.by == QLatin1String(cases[i].readBy), qPrintable(what + QLatin1String(" went ") + now.by));
            if (*cases[i].readDir) QVERIFY2(now.dir == QLatin1String(cases[i].readDir), qPrintable(what + QLatin1String(" went ") + now.dir));
        }
    }

    // The common effects are written with the names the standard has for them and the filter of each (this kind of file is not read for
    // animations): nothing is left out.
    void odpWritesTheCommonEffects()
    {
        auto d = deck::newPresentation();
        const int at = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        Page &slide = *d->pages[at];
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(20, 400, 60, 40);
        s->fill = Fill::solid(ColorRef::rgb(Qt::red));
        slide.items.push_back(s);
        const int number = deck::shapeNumber(slide, s->id);
        deck::AnimSequence seq;
        struct Case { const char *kind, *variant, *preset, *type, *subtype; };
        const Case cases[] = {{"entr.blinds", "vertical", "ooo-entrance-venetian-blinds", "blindsWipe", "vertical"}, {"entr.checkerboard", "down", "ooo-entrance-checkerboard", "checkerBoardWipe", "down"},
                              {"entr.randombars", "horizontal", "ooo-entrance-random-bars", "randomBarWipe", "horizontal"}, {"entr.box", "out", "ooo-entrance-box", "irisWipe", "rectangle"},
                              {"exit.circle", "in", "ooo-exit-circle", "ellipseWipe", "circle"}, {"entr.diamond", "in", "ooo-entrance-diamond", "irisWipe", "diamond"},
                              {"entr.plus", "in", "ooo-entrance-plus", "fourBoxWipe", "cornersIn"}, {"entr.wheel", "s3", "ooo-entrance-wheel", "pinWheelWipe", "threeBlade"},
                              {"entr.dissolve", "none", "ooo-entrance-dissolve-in", "dissolve", "default"}, {"entr.peek", "left", "ooo-entrance-peek-in", "barWipe", "leftToRight"},
                              {"exit.dissolve", "none", "ooo-exit-dissolve", "dissolve", "default"}, {"entr.flash", "none", "ooo-entrance-flash-once", "", ""},
                              {"entr.stretch", "left", "ooo-entrance-stretchy", "", ""}, {"entr.swivel", "vertical", "ooo-entrance-swivel", "fade", "crossfade"}, {"entr.spiral", "none", "ooo-entrance-spiral-in", "", ""},
                              {"entr.bounce", "none", "ooo-entrance-bounce", "fade", "crossfade"}, {"emph.transparency", "none", "ooo-emphasis-transparency", "", ""},
                              {"entr.wheel", "s1", "ooo-entrance-wheel", "pinWheelWipe", "oneBlade"}, {"exit.wheel", "s8", "ooo-exit-wheel", "pinWheelWipe", "eightBlade"},
                              {"exit.stretch", "across", "ooo-exit-contract", "", ""}, {"exit.checkerboard", "down", "ooo-exit-checkerboard", "checkerBoardWipe", "down"}};
        // presentation:preset-sub-type as the presentation program's own effect list spells it: a spoke count alone, "downward", and so on
        const char *const subs[] = {"vertical", "downward", "horizontal", "out", "in", "in", "in", "3", "", "from-left", "", "", "from-left", "vertical", "", "", "", "1", "8", "", "downward"};
        static_assert(std::size(subs) == 21, "one sub-type for each case");
        for (const Case &c : cases) {
            deck::Anim an = deck::makeAnim(QString::fromLatin1(c.kind), number);
            an.variant = QString::fromLatin1(c.variant);
            seq.add(an);
        }
        deck::setAnimations(*d, slide, seq);
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        QDomDocument dom;
        QVERIFY(office::parseXml(zip.value(QStringLiteral("content.xml")), &dom, &err));
        QStringList presets;
        QList<QDomElement> effects;
        for (const QDomElement &p : odptest::byName(dom, "anim:par"))
            if (!odptest::attrOf(p, "presentation:preset-id").isEmpty()) {
                presets << odptest::attrOf(p, "presentation:preset-id");
                effects << p;
            }
        QCOMPARE(int(presets.size()), int(std::size(cases)));
        for (size_t i = 0; i < std::size(cases); ++i) {
            QCOMPARE(presets[int(i)], QString::fromLatin1(cases[i].preset));
            QCOMPARE(odptest::attrOf(effects[int(i)], "presentation:preset-sub-type"), QString::fromLatin1(subs[i]));
            const QList<QDomElement> filters = odptest::byName(effects[int(i)], "anim:transitionFilter");
            if (!*cases[i].type) {
                QVERIFY2(filters.isEmpty(), cases[i].kind);
                continue;
            }
            QVERIFY2(filters.size() == 1, cases[i].kind);
            QCOMPARE(odptest::attrOf(filters[0], "smil:type"), QString::fromLatin1(cases[i].type));
            QCOMPARE(odptest::attrOf(filters[0], "smil:subtype"), QString::fromLatin1(cases[i].subtype));
        }
        QCOMPARE(odptest::attrOf(odptest::byName(effects[3], "anim:transitionFilter").value(0), "smil:direction"), QString());       // box out: the standard's own way
        QCOMPARE(odptest::attrOf(odptest::byName(effects[5], "anim:transitionFilter").value(0), "smil:direction"), QStringLiteral("reverse"));   // diamond in
        QCOMPARE(odptest::attrOf(odptest::byName(effects[4], "anim:transitionFilter").value(0), "smil:mode"), QStringLiteral("out"));    // an exit
    }

    // The animations are written as the other suite writes them: a timing root with the main sequence, a step for each click, the effects that
    // start with or after the one before in the groups of that step, each effect as the standard names it with the parts that do it (show,
    // fade, fly, wipe, zoom, spin, grow), aimed at objects by the ids they have, and at the paragraphs of a list by those they have.
    void odpWritesAnimationsAsTheOtherSuiteDoes()
    {
        auto d = deck::newPresentation();
        const int at = deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        Page &slide = *d->pages[at];
        auto shape = [&](const char *name, double x) {
            auto s = std::make_shared<ShapeItem>();
            s->name = QString::fromLatin1(name);
            s->rect = QRectF(x, 400, 60, 40);
            s->fill = Fill::solid(ColorRef::rgb(Qt::red));
            slide.items.push_back(s);
            return s->id;
        };
        const QString a = shape("A", 20), b = shape("B", 100), c = shape("C", 180), e = shape("E", 260), f = shape("F", 340), g = shape("G", 420);
        TextItem *body = nullptr;
        for (const ItemPtr &it : slide.items)
            if (deck::placeholderType(*it) == QLatin1String("obj")) body = static_cast<TextItem *>(it.get());
        QVERIFY(body);
        d->storyDoc(body->storyId)->setPlainText(QStringLiteral("one\ntwo\nthree"));
        deck::AnimSequence seq;
        auto add = [&](const char *kind, const QString &id, deck::EffectStart start, const QString &variant = QString()) {
            deck::Anim an = deck::makeAnim(QString::fromLatin1(kind), deck::shapeNumber(slide, id));
            an.start = start;
            if (!variant.isEmpty()) an.variant = variant;
            seq.add(an);
        };
        add("entr.fade", a, deck::EffectStart::OnClick);
        add("entr.fly", b, deck::EffectStart::WithPrevious, QStringLiteral("bottom"));
        add("entr.wipe", c, deck::EffectStart::AfterPrevious, QStringLiteral("left"));
        add("emph.spin", e, deck::EffectStart::OnClick);
        add("emph.growshrink", f, deck::EffectStart::OnClick);
        add("entr.zoom", g, deck::EffectStart::OnClick);
        add("exit.fade", a, deck::EffectStart::OnClick);
        // The text of the body, one click for each paragraph.
        deck::Anim paragraph = deck::makeAnim(QStringLiteral("entr.appear"), deck::shapeNumber(slide, body->id));
        seq.add(paragraph);
        deck::setByParagraph(seq, int(seq.effects.size()) - 1, true, *d, slide);
        deck::setAnimations(*d, slide, seq);
        QVERIFY(!deck::timelineOf(slide).isEmpty());

        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QDomDocument dom;
        QVERIFY(office::parseXml(zip.value(QStringLiteral("content.xml")), &dom, &err));
        const QDomElement page = odptest::byName(dom, "draw:page").value(1);
        QVERIFY(!page.isNull());
        const QList<QDomElement> pars = odptest::byName(page, "anim:par");
        QVERIFY(pars.size() > 5);
        // The root and the main sequence.
        QVERIFY(content.contains(QStringLiteral("presentation:node-type=\"timing-root\"")));
        QVERIFY(content.contains(QStringLiteral("<anim:seq smil:dur=\"indefinite\" presentation:node-type=\"main-sequence\">")));
        // A step for each click: fade A; spin E; grow F; zoom G; fade-out A; and three paragraphs.
        int steps = 0;
        QStringList types;
        for (const QDomElement &p : pars) {
            if (odptest::attrOf(p, "smil:begin") == QLatin1String("next")) ++steps;
            const QString type = odptest::attrOf(p, "presentation:node-type");
            if (type == QLatin1String("on-click") || type == QLatin1String("with-previous") || type == QLatin1String("after-previous"))
                types << type + QLatin1Char(' ') + odptest::attrOf(p, "presentation:preset-id");
        }
        QCOMPARE(steps, 8);
        QCOMPARE(types.mid(0, 3), (QStringList{QStringLiteral("on-click ooo-entrance-fade-in"), QStringLiteral("with-previous ooo-entrance-fly-in"), QStringLiteral("after-previous ooo-entrance-wipe")}));
        QVERIFY(types.contains(QStringLiteral("on-click ooo-emphasis-spin")));
        QVERIFY(types.contains(QStringLiteral("on-click ooo-emphasis-grow-and-shrink")));
        QVERIFY(types.contains(QStringLiteral("on-click ooo-entrance-fade-in-and-zoom")));
        QVERIFY(types.contains(QStringLiteral("on-click ooo-exit-fade-out")));
        // The parts that do it, as the other suite writes them.
        QVERIFY(content.contains(QStringLiteral("smil:attributeName=\"visibility\" smil:to=\"visible\"")));
        QVERIFY(content.contains(QStringLiteral("smil:type=\"fade\" smil:subtype=\"crossfade\"")));
        QVERIFY(content.contains(QStringLiteral("smil:attributeName=\"y\" smil:values=\"1+height/2;y\"")));
        QVERIFY(content.contains(QStringLiteral("smil:type=\"barWipe\" smil:subtype=\"leftToRight\"")));
        QVERIFY(content.contains(QStringLiteral("smil:attributeName=\"width\" smil:values=\"0;width\"")));
        QVERIFY(content.contains(QStringLiteral("smil:by=\"360\" smil:attributeName=\"transform\" svg:type=\"rotate\"")) || content.contains(QStringLiteral("svg:type=\"rotate\"")));
        QVERIFY(content.contains(QStringLiteral("svg:type=\"scale\"")));
        QVERIFY(content.contains(QStringLiteral("smil:mode=\"out\"")));
        // What the effects aim at is in the page, by its id: the six shapes, and the three paragraphs of the body.
        QSet<QString> ids;
        QList<QDomElement> all;
        for (QDomNode n = page.firstChild(); !n.isNull(); n = n.nextSibling()) all << n.toElement();
        // Every element of the page, at any depth.
        QList<QDomElement> queue = all;
        all.clear();
        while (!queue.isEmpty()) {
            const QDomElement el = queue.takeFirst();
            if (el.isNull()) continue;
            all << el;
            for (QDomNode n = el.firstChild(); !n.isNull(); n = n.nextSibling()) queue << n.toElement();
        }
        for (const QDomElement &el : std::as_const(all)) {
            if (const QString id = odptest::attrOf(el, "draw:id"); !id.isEmpty()) ids.insert(id);
            if (const QString tid = odptest::attrOf(el, "text:id"); !tid.isEmpty()) ids.insert(tid);
        }
        QVERIFY(ids.size() >= 9);
        for (const QDomElement &el : std::as_const(all)) {
            const QString target = odptest::attrOf(el, "smil:targetElement");
            if (!target.isEmpty()) QVERIFY2(ids.contains(target), qPrintable(target));
        }
        // The page still reads (its animations are left out of the model, as before).
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 2);
    }

    // What no animation form here has is left out and said so: effects that wait for a click on an object, and the colors that change.
    void odpSaysWhichAnimationsItLeftOut()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(20, 20, 60, 40);
        s->fill = Fill::solid(ColorRef::rgb(Qt::red));
        slide.items.push_back(s);
        const int number = deck::shapeNumber(slide, s->id);
        // A hand-made timing with an effect that changes a color (no form here), beside one that fades.
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), number));
        deck::setAnimations(*d, slide, seq);
        QString timing = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(!timing.isEmpty());
        QString err;
        QStringList skipped;
        QVERIFY(!deck::exportOdp(*d, false, &err, &skipped).isEmpty());
        QVERIFY(skipped.isEmpty());
        // An effect whose parts are all colors can't be written.
        const QString colorsOnly = QStringLiteral("<p:timing xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" restart=\"never\" nodeType=\"tmRoot\"><p:childTnLst>"
            "<p:seq concurrent=\"1\" nextAc=\"seek\"><p:cTn id=\"2\" dur=\"indefinite\" nodeType=\"mainSeq\"><p:childTnLst><p:par><p:cTn id=\"3\" fill=\"hold\"><p:stCondLst><p:cond delay=\"indefinite\"/></p:stCondLst><p:childTnLst>"
            "<p:par><p:cTn id=\"4\" fill=\"hold\"><p:stCondLst><p:cond delay=\"0\"/></p:stCondLst><p:childTnLst><p:par><p:cTn id=\"5\" presetID=\"3\" presetClass=\"emph\" presetSubtype=\"0\" fill=\"hold\" nodeType=\"clickEffect\">"
            "<p:stCondLst><p:cond delay=\"0\"/></p:stCondLst><p:childTnLst><p:animClr clrSpc=\"rgb\" dir=\"cw\"><p:cBhvr><p:cTn id=\"6\" dur=\"500\" fill=\"hold\"/><p:tgtEl><p:spTgt spid=\"%1\"/></p:tgtEl>"
            "<p:attrNameLst><p:attrName>fillcolor</p:attrName></p:attrNameLst></p:cBhvr><p:to><a:srgbClr xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" val=\"0000FF\"/></p:to></p:animClr>"
            "</p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:seq></p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>").arg(number);
        slide.props[QStringLiteral("timingXml")] = colorsOnly;
        skipped.clear();
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY(!bytes.isEmpty());
        QCOMPARE(int(skipped.size()), 1);
        QVERIFY2(skipped[0].contains(QStringLiteral("Slide 1")) && skipped[0].contains(QStringLiteral("animation")), qPrintable(skipped[0]));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        QVERIFY(!zip.value(QStringLiteral("content.xml")).contains("anim:par"));
    }

    void whatTheFileHoldsComesBackInBothFormats()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const char *ext : {"pptx", "odp"}) {
            auto d = readBackDeck();
            QVERIFY(d);
            const QStringList before = readBackModel(*d);
            QVERIFY2(before.size() >= 17, qPrintable(before.join(QLatin1Char('\n'))));
            QString err;
            QStringList skipped;
            const QString path = dir.filePath(QStringLiteral("a.") + QLatin1String(ext));
            QVERIFY2(deck::saveAnyPresentationFile(*d, path, &err, &skipped), qPrintable(err));
            // Nothing that is kept is said to be left out.
            QVERIFY2(!skipped.join(QLatin1Char('\n')).contains(QStringLiteral("comments")), qPrintable(skipped.join(QLatin1Char('\n'))));
            auto back = deck::importAnyPresentationFile(path, &err);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(readBackModel(*back), before);
            // Edit an effect that was read back and a comment, save again, reopen: the same as the edited presentation.
            deck::AnimSequence seq = deck::readAnimations(*back->pages[1], back.get());
            QVERIFY(seq.effects.size() > 3);
            seq.effects[1].delay += 250;
            seq.effects[2].duration += 100;
            deck::setAnimations(*back, *back->pages[1], seq);
            const QString id = comments::commentsOf(*back->pages[1]).value(0).id;
            QVERIFY(!comments::addReply(*back->pages[1], id, comments::CommentAuthor{QStringLiteral("Kim"), QStringLiteral("K")}, QStringLiteral("Later"), QDateTime(QDate(2026, 11, 1), QTime(8, 0), QTimeZone::utc())).isEmpty());
            const QStringList edited = readBackModel(*back);
            QVERIFY(edited != before);
            const QString again = dir.filePath(QStringLiteral("b.") + QLatin1String(ext));
            QVERIFY2(deck::saveAnyPresentationFile(*back, again, &err), qPrintable(err));
            auto twice = deck::importAnyPresentationFile(again, &err);
            QVERIFY2(twice, qPrintable(err));
            QCOMPARE(readBackModel(*twice), edited);
        }
    }

    // Motion paths, and the effects that wait for a click on an object, saved as an .odp through the window and opened again: each is on the same slide and object, with the same
    // way to start, delay, length, and path, and the save no longer says they are lost.
    void motionPathsAndClicksOnObjectsComeBackThroughTheWindow()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Document &doc = *w.editor()->doc();
        QVector<int> nums;
        w.editor()->change(QStringLiteral("Add"), [&] {
            for (int i = 0; i < 4; ++i) {
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(20 + 80 * i, 300, 60, 40);
                s->fill = Fill::solid(ColorRef::rgb(Qt::red));
                doc.pages[0]->items.push_back(s);
                nums << deck::shapeNumber(*doc.pages[0], s->id);
            }
        });
        const deck::EffectKind *pathKind = nullptr;
        for (const deck::EffectKind &k : deck::effectKinds())
            if (k.cls == deck::EffectClass::MotionPath && !pathKind) pathKind = &k;
        QVERIFY(pathKind && pathKind->variants.size() > 3);
        auto standard = [&](int shape, int variant, deck::EffectStart start, int delay, int duration) {
            deck::Anim a = deck::makeAnim(*pathKind, shape);
            a.variant = pathKind->variants[variant].key;
            a.start = start;
            a.delay = delay;
            a.duration = duration;
            return a;
        };
        auto drawn = [&](int shape, const QString &path, deck::EffectStart start, int delay, int duration) {
            deck::Anim a = standard(shape, 0, start, delay, duration);
            a = deck::withDrawnPath(a, path);
            a.start = start;
            return a;
        };
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), nums[0]));
        seq.add(standard(nums[0], 1, deck::EffectStart::AfterPrevious, 250, 1500));
        seq.add(drawn(nums[1], QStringLiteral("M 0 0 L 0.1 0.2 C 0.2 0.3 0.3 0.1 0.4 0.4"), deck::EffectStart::OnClick, 0, 3000));
        seq.add(drawn(nums[1], QStringLiteral("M 0 0 L -0.1 0.05"), deck::EffectStart::WithPrevious, 100, 800));
        deck::TriggerSeq on2;
        on2.shape = nums[2];
        on2.effects << deck::makeAnim(QStringLiteral("entr.fade"), nums[3]) << standard(nums[3], 3, deck::EffectStart::WithPrevious, 0, 1200)
                    << drawn(nums[3], QStringLiteral("M 0 0 L 0.3 0 L 0.3 0.3"), deck::EffectStart::AfterPrevious, 50, 700);
        on2.effects[0].start = deck::EffectStart::OnClick;
        seq.triggers << on2;
        deck::TriggerSeq on3;
        on3.shape = nums[3];
        on3.effects << drawn(nums[0], QStringLiteral("M 0 0 L 0 -0.2"), deck::EffectStart::OnClick, 0, 500);
        seq.triggers << on3;
        w.editor()->change(QStringLiteral("Animate"), [&] { deck::setAnimations(doc, *doc.pages[0], seq); });
        auto model = [](const Document &d) {
            QStringList m;
            auto place = [&](int shape) {
                int at = -1;
                for (int k = 0; k < d.pages[0]->items.size(); ++k)
                    if (d.pages[0]->items[k]->sourceId == shape) at = k;
                return at;
            };
            const deck::AnimSequence got = deck::readAnimations(*d.pages[0], &d);
            auto line = [&](const QString &where, const deck::Anim &a) {
                m << QStringLiteral("%1|%2|%3|class %4|start %5|%6 ms|delay %7|shape %8|custom %9").arg(where, a.kind, a.variant).arg(int(a.cls)).arg(int(a.start)).arg(a.duration).arg(a.delay).arg(place(a.shape)).arg(a.custom());
            };
            for (const deck::Anim &a : got.effects) line(QStringLiteral("main"), a);
            for (const deck::TriggerSeq &t : got.triggers)
                for (const deck::Anim &a : t.effects) line(QStringLiteral("click on %1").arg(place(t.shape)), a);
            // The paths as the timeline plays them.
            const deck::Timeline tl = deck::timelineOf(*d.pages[0]);
            auto paths = [&](const QString &where, const QVector<deck::Effect> &effects) {
                for (const deck::Effect &e : effects)
                    for (const deck::Behavior &b : e.behaviors) {
                        if (b.kind != deck::Behavior::Kind::Motion) continue;
                        QStringList pts;
                        for (int i = 0; i < b.path.elementCount(); ++i) pts << QStringLiteral("%1,%2,%3").arg(int(b.path.elementAt(i).type)).arg(b.path.elementAt(i).x, 0, 'f', 3).arg(b.path.elementAt(i).y, 0, 'f', 3);
                        m << QStringLiteral("path %1|%2|begin %3|%4|%5").arg(where).arg(place(b.target.shape)).arg(e.begin).arg(b.timing.duration).arg(pts.join(QLatin1Char(' ')));
                    }
            };
            for (const deck::Step &st : tl.steps) paths(QStringLiteral("main"), st.effects);
            for (const deck::Trigger &t : tl.triggers) paths(QStringLiteral("click on %1").arg(place(t.shape)), t.effects);
            return m;
        };
        const QStringList before = model(doc);
        QVERIFY2(before.size() >= 14, qPrintable(before.join(QLatin1Char('\n'))));
        QStringList seenLost;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
            seenLost = a.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        for (const char *ext : {"odp", "pptx"}) {
            const QString path = dir.filePath(QStringLiteral("m.") + QLatin1String(ext));
            jp::lossyForgetAll();
            seenLost.clear();
            QVERIFY(w.saveTo(path));
            QVERIFY2(!seenLost.join(QLatin1Char('\n')).contains(QStringLiteral("some animations")), qPrintable(seenLost.join(QLatin1Char('\n'))));
            QString err;
            auto back = deck::importAnyPresentationFile(path, &err);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(model(*back), before);
            if (QLatin1String(ext) == QLatin1String("odp")) {
                QStringList notes;
                QVERIFY(deck::importOdp(fileBytes(path), &err, &notes));
                QVERIFY2(!notes.join(QLatin1Char('\n')).contains(QStringLiteral("animation effect")), qPrintable(notes.join(QLatin1Char('\n'))));
            }
        }
    }

    // The motion paths of a slide have at most deck::kMaxMotionPathElements elements together (the writer holds itself to the same): at the limit all come back, past it the effect is left out and counted.
    void odpMotionPathsAreBoundedByTheSharedLimit()
    {
        const QString head = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">"), tail = QStringLiteral("</draw:page>");
        const QString shapeXml = QStringLiteral("<draw:custom-shape draw:id=\"a\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        auto motion = [](int elements) {
            QString path = QStringLiteral("M 0 0");
            for (int i = 1; i < elements; ++i) path += (i % 2 ? QStringLiteral(" L 0.1 0.1") : QStringLiteral(" L 0.2 0.2"));
            return QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"motion-path\"><anim:animateMotion smil:dur=\"2s\" smil:targetElement=\"a\" svg:path=\"") + path + QStringLiteral("\"/></anim:par>");
        };
        auto open = [&](const QString &effects, QStringList *skipped) {
            const QString timing = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + effects +
                                   QStringLiteral("</anim:par></anim:par></anim:seq></anim:par>");
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), head + shapeXml + timing + tail)), &err, skipped);
            if (!d) qWarning("%s", qPrintable(err));
            return d;
        };
        const int most = deck::kMaxMotionPathElements;
        QStringList skipped;
        auto d = open(motion(most), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 1);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        skipped.clear();
        d = open(motion(most + 1), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("1 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // Together, not each: two paths that are each within the limit but not both.
        skipped.clear();
        d = open(motion(most / 2) + motion(most / 2 + 1), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 1);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("1 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // A path that is not one this reader maps (an arc) is left out and counted, never guessed.
        skipped.clear();
        d = open(QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"motion-path\"><anim:animateMotion smil:dur=\"2s\" smil:targetElement=\"a\" svg:path=\"M 0 0 A 1 1 0 0 1 0.2 0.2\"/></anim:par>"), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("1 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // ---- damaged files: custom effects, sounds on effects, and text by word or by letter

    // A slide with one shape `a` and the given effects (in one click step), read as the app reads a file.
    static std::unique_ptr<Document> openWithEffects(const QString &effects, QStringList *skipped, const QMap<QString, QByteArray> &parts = {})
    {
        const QString head = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">");
        const QString shapeXml = QStringLiteral("<draw:custom-shape draw:id=\"a\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        const QString timing = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + effects +
                               QStringLiteral("</anim:par></anim:par></anim:seq></anim:par>");
        QString err;
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), head + shapeXml + timing + QStringLiteral("</draw:page>")), odptest::odpStyles(), parts), &err, skipped);
        if (!d) qWarning("%s", qPrintable(err));
        return d;
    }
    static QString customEffect(const QString &parts, const QString &attrs = QString())
    {
        return QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\"") + attrs + QStringLiteral(">") + parts + QStringLiteral("</anim:par>");
    }
    static QString showPart() { return QStringLiteral("<anim:set smil:dur=\"0.001s\" smil:fill=\"hold\" smil:targetElement=\"a\" smil:attributeName=\"visibility\" smil:to=\"visible\"/>"); }
    static QString fadeEffect(const QString &inner = QString(), const QString &before = QString(), const QString &after = QString())
    {
        return QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-fade-in\">") + before + showPart() +
               QStringLiteral("<anim:transitionFilter smil:dur=\"0.5s\" smil:targetElement=\"a\" smil:type=\"fade\" smil:subtype=\"crossfade\"/>") + inner + after + QStringLiteral("</anim:par>");
    }

    // Effects of no standard kind read back from a file with parts that are too many, too long, or not what they say: each is left out and counted, never guessed, and the work stays
    // bounded. Fails when off: yes (with the limits removed the largest effects are read in full).
    void odpCustomEffectsFromADamagedFileAreBounded()
    {
        QStringList skipped;
        // A good one is read: a part that moves in, and one that wipes.
        auto good = QStringLiteral("<anim:animate smil:dur=\"1s\" smil:fill=\"hold\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"x-width;x\" smil:keyTimes=\"0;1\"/>");
        auto d = openWithEffects(customEffect(showPart() + good, QStringLiteral(" smil:begin=\"0s\"")), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 1);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        // Too many keyframes, a formula that is not one, and a name of a value that is not a number: one left out each, counted together.
        QString many;
        for (int i = 0; i < 100000; ++i) many += QStringLiteral("0;");
        many += QStringLiteral("1");
        const QString bad[] = {
            QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"") + many + QStringLiteral("\"/>"),
            QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"system(1);x\" smil:keyTimes=\"0;1\"/>"),
            QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"x;x\" smil:keyTimes=\"0;1;2\"/>"),
            QStringLiteral("<anim:animateColor smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"fill-color\" smil:to=\"#ff0000\"/>"),
            QStringLiteral("<anim:transitionFilter smil:dur=\"1s\" smil:targetElement=\"a\" smil:type=\"noSuchWipe\" smil:subtype=\"x\"/>"),
        };
        QString effects;
        for (const QString &part : bad) effects += customEffect(showPart() + part);
        skipped.clear();
        d = openWithEffects(effects, &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("5 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // More parts than an effect holds.
        QString parts = showPart();
        for (int i = 0; i < deck::kMaxEffectBehaviors + 100; ++i) parts += good;
        skipped.clear();
        d = openWithEffects(customEffect(parts), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("1 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // Many effects, each with the most parts: the slide's custom effects are held to what they may come to together, and the rest said to be left out.
        const QString sixty = showPart() + good.repeated(60) + QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"") + QString(190, QLatin1Char(' ')) + QStringLiteral("1;x\" smil:keyTimes=\"0;1\"/>");
        effects.clear();
        for (int i = 0; i < 1500; ++i) effects += customEffect(sixty);
        skipped.clear();
        d = openWithEffects(effects, &skipped);
        QVERIFY(d);
        const int kept = int(deck::readAnimations(*d->pages[0], d.get()).effects.size());
        QVERIFY2(kept > 0 && kept < 1500, qPrintable(QString::number(kept)));
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("effects with no standard form than fit in 4 MB")), qPrintable(skipped.join(QLatin1Char('\n'))));
        QVERIFY(d->pages[0]->props.value(QStringLiteral("timingXml")).toString().size() < (6 << 20));
    }

    // The sound of an effect is a file of the package: a name that goes outside it, a place that is not a file, a part that is not a sound, and one that is too large leave the effect
    // with no sound, said so, and the effect kept; the same file named twice is kept once. Fails when off: yes (with the sound not read, the good one has none).
    void odpEffectSoundsFromADamagedFileAreChecked()
    {
        const QByteArray wav = []() {
            QByteArray pcm(1600, '\x10');
            auto le32 = [](quint32 v) { return QByteArray(reinterpret_cast<const char *>(&v), 4); };
            auto le16 = [](quint16 v) { return QByteArray(reinterpret_cast<const char *>(&v), 2); };
            const QByteArray fmt = le16(1) + le16(1) + le32(8000) + le32(16000) + le16(2) + le16(16);
            return "RIFF" + le32(quint32(4 + 8 + fmt.size() + 8 + pcm.size())) + "WAVE" + "fmt " + le32(quint32(fmt.size())) + fmt + "data" + le32(quint32(pcm.size())) + pcm;
        }();
        QByteArray huge(int(deck::kMaxEffectSoundBytes) + 1, '\0');
        huge.replace(0, wav.size(), wav);
        const QMap<QString, QByteArray> parts{{QStringLiteral("Media/tone.wav"), wav}, {QStringLiteral("Media/take..2.wav"), wav}, {QStringLiteral("Media/Track 1: intro.wav"), wav}, {QStringLiteral("Media/notes.txt"), QByteArray("http://example.test/list.m3u8\nplease fetch")}, {QStringLiteral("Media/huge.wav"), huge},
                                             {QStringLiteral("Media/picture.wav"), QByteArray("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16) + QByteArray(100, '\x07')}, {QStringLiteral("Media/clip.ogg"), QByteArray("OggS\0\x02", 6) + QByteArray(100, '\x07')}};
        auto audio = [](const QString &href) { return QStringLiteral("<anim:audio smil:begin=\"0s\" xlink:href=\"%1\"/>").arg(href); };
        QStringList skipped;
        auto d = openWithEffects(fadeEffect(audio(QStringLiteral("Media/tone.wav"))) + fadeEffect(audio(QStringLiteral("./Media/tone.wav"))), &skipped, parts);
        QVERIFY(d);
        deck::AnimSequence seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 2);
        QCOMPARE(seq.effects[0].sound, deck::SoundKind::File);
        QCOMPARE(d->media.value(seq.effects[0].soundMedia).bytes, wav);
        QCOMPARE(seq.effects[1].soundMedia, seq.effects[0].soundMedia);
        QCOMPARE(int(d->media.size()), 1);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        for (const char *href : {"../Media/tone.wav", "Media/../Media/tone.wav", "Media/..", "drive:Media/tone.wav", "/Media/tone.wav", "http://example.test/tone.wav", "file:///etc/passwd", "Media/missing.wav", "Media/notes.txt", "Media/huge.wav", "Media/picture.wav", "C:\\tone.wav", ""}) {
            skipped.clear();
            d = openWithEffects(fadeEffect(audio(QString::fromLatin1(href))), &skipped, parts);
            QVERIFY(d);
            seq = deck::readAnimations(*d->pages[0], d.get());
            QCOMPARE(int(seq.effects.size()), 1);
            QCOMPARE(seq.effects[0].sound, deck::SoundKind::None);
            QVERIFY2(d->media.isEmpty(), href);
            QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("sounds of animation effects could not be read")), href);
        }
        // A plain name with dots or a colon inside the package is kept; one that goes up is not.
        for (const char *href : {"Media/take..2.wav", "Media/Track 1: intro.wav"}) {
            skipped.clear();
            d = openWithEffects(fadeEffect(audio(QString::fromLatin1(href))), &skipped, parts);
            QVERIFY(d);
            seq = deck::readAnimations(*d->pages[0], d.get());
            QCOMPARE(int(seq.effects.size()), 1);
            QVERIFY2(seq.effects[0].sound == deck::SoundKind::File, href);
            QVERIFY2(skipped.isEmpty(), href);
        }
        // Another kind of sound is read by its first bytes, not by its name.
        skipped.clear();
        d = openWithEffects(fadeEffect(audio(QStringLiteral("Media/clip.ogg"))), &skipped, parts);
        QVERIFY(d);
        seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 1);
        QCOMPARE(seq.effects[0].sound, deck::SoundKind::File);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        // Two sounds on one effect, or one that begins late: kept without a sound, and said.
        skipped.clear();
        d = openWithEffects(fadeEffect(audio(QStringLiteral("Media/tone.wav")) + audio(QStringLiteral("Media/tone.wav"))), &skipped, parts);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 1);
        QCOMPARE(deck::readAnimations(*d->pages[0], d.get()).effects[0].sound, deck::SoundKind::None);
        QVERIFY(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("could not be read")));
    }

    // Text by word or by letter from a damaged file: a kind that has no match (by paragraph), one inside another, and a time that is not a time. The first two are left out and counted;
    // a time past what a share of the effect can be is kept as a time (no more than the limit); and a long run of them is read in bounded work.
    // Fails when off: yes (with the iterate not read, the good one is all at once).
    void odpTextBuildFromADamagedFileIsRead()
    {
        auto iterate = [](const QString &type, const QString &interval, const QString &extra = QString(), const QString &inner = QString()) {
            return QStringLiteral("<anim:iterate smil:begin=\"0s\" smil:targetElement=\"a\" anim:sub-item=\"text\" anim:iterate-type=\"%1\" anim:iterate-interval=\"%2\"%3>").arg(type, interval, extra) + showPart() +
                   QStringLiteral("<anim:transitionFilter smil:dur=\"0.5s\" smil:targetElement=\"a\" smil:type=\"fade\" smil:subtype=\"crossfade\"/>") + inner + QStringLiteral("</anim:iterate>");
        };
        auto effect = [](const QString &inner) { return QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-fade-in\">") + inner + QStringLiteral("</anim:par>"); };
        QStringList skipped;
        auto d = openWithEffects(effect(iterate(QStringLiteral("by-letter"), QStringLiteral("0.125s"))), &skipped);
        QVERIFY(d);
        deck::AnimSequence seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 1);
        QVERIFY(!seq.effects[0].custom());
        QCOMPARE(seq.effects[0].textBuild, deck::TextBuild::ByLetter);
        QCOMPARE(seq.effects[0].textDelay, 25);   // (a quarter of the half second)
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        // No match: by paragraph, one inside another.
        skipped.clear();
        d = openWithEffects(effect(iterate(QStringLiteral("by-paragraph"), QStringLiteral("0.1s"))) + effect(iterate(QStringLiteral("by-word"), QStringLiteral("0.1s"), QString(), iterate(QStringLiteral("by-letter"), QStringLiteral("0.1s")))), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("2 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // A time that is no time is the usual share; one that is huge is held to the limit, and kept as a time of its own.
        skipped.clear();
        d = openWithEffects(effect(iterate(QStringLiteral("by-word"), QStringLiteral("soon"))) + effect(iterate(QStringLiteral("by-word"), QStringLiteral("99999s"))) + effect(iterate(QStringLiteral("by-word"), QStringLiteral("0.1s"), QStringLiteral(" xmlns:jo=\"urn:jeffoffice:names:extension:1.0\" jo:iterate-percent=\"1e99\""))), &skipped);
        QVERIFY(d);
        seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 3);
        QCOMPARE(seq.effects[0].textBuild, deck::TextBuild::ByWord);
        QCOMPARE(seq.effects[0].textDelay, 10);
        QVERIFY(seq.effects[1].custom());
        const deck::Timeline tl = deck::timelineOf(*d->pages[0]);
        QCOMPARE(int(tl.steps.size()), 3);   // (a click for each)
        QCOMPARE(tl.steps[1].effects[0].iterate, 1);
        QCOMPARE(tl.steps[1].effects[0].iterateMs, deck::kMaxIterateMs);
        QCOMPARE(seq.effects[2].textDelay, 20);   // (the share the file gives is not a share: its time is a fifth of the half second)
        // A time the file gives that is changed (no time, or past the limit) is said at opening; one that is kept as it is, is not.
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("time between the words or letters of some animation effects")), qPrintable(skipped.join(QLatin1Char('\n'))));
        for (const char *time : {"soon", "99999s", "1e308s", ""}) {
            skipped.clear();
            d = openWithEffects(effect(iterate(QStringLiteral("by-word"), QString::fromLatin1(time))), &skipped);
            QVERIFY(d);
            QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 1);
            QCOMPARE(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("time between the words or letters")), QLatin1String(time) != QLatin1String(""));
        }
        skipped.clear();
        d = openWithEffects(effect(iterate(QStringLiteral("by-word"), QStringLiteral("0.1s"), QStringLiteral(" xmlns:jo=\"urn:jeffoffice:names:extension:1.0\" jo:iterate-percent=\"1e99\""))), &skipped);
        QVERIFY(d);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        // A long run of nodes inside one by-letter effect is read in bounded work: the reader stops at the slide's node budget, and the effect, whose last part (hiding it at the next click)
        // is past that, is left out and counted; with no bound the last part is reached and the effect is kept.
        QString run;
        for (int i = 0; i < 60000; ++i) run += QStringLiteral("<anim:par/>");
        const QString hide = QStringLiteral("<anim:set smil:targetElement=\"a\" smil:attributeName=\"visibility\" smil:to=\"hidden\"/>");
        skipped.clear();
        d = openWithEffects(effect(iterate(QStringLiteral("by-letter"), QStringLiteral("0.125s"), QString(), run + hide)), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("1 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // The same effect with a short run is kept, with its hiding.
        skipped.clear();
        d = openWithEffects(effect(iterate(QStringLiteral("by-letter"), QStringLiteral("0.125s"), QString(), QStringLiteral("<anim:par/>").repeated(100) + hide)), &skipped);
        QVERIFY(d);
        seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 1);
        QCOMPARE(seq.effects[0].after, deck::AfterEffect::HideOnNextClick);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // Parts nested deeper than the reader walks are not dropped quietly: the effect is left out and the open says so; the same effect with its parts near the top is kept.
    // Fails when off: yes (with the depth cut left silent, the deep effect is kept with fewer parts and nothing is said).
    void odpPartsNestedTooDeepAreToldAtOpening()
    {
        const QString good = QStringLiteral("<anim:animate smil:dur=\"1s\" smil:fill=\"hold\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"x-width;x\" smil:keyTimes=\"0;1\"/>");
        auto nested = [&](int levels) {
            QString open, close;
            for (int i = 0; i < levels; ++i) open += QStringLiteral("<anim:par>"), close += QStringLiteral("</anim:par>");
            return showPart() + open + good + close;
        };
        QStringList skipped;
        auto d = openWithEffects(customEffect(nested(5)), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 1);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        skipped.clear();
        d = openWithEffects(customEffect(nested(20)) + fadeEffect(QStringLiteral("<anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par><anim:par>") + good +
                                                                  QStringLiteral("</anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par></anim:par>")),
                            &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("2 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // The sound of an effect that was then left out (here: past what a slide's custom effects may come to) does not stay in the saved file: read back, the document holds no sound, and the
    // saved package has no Media/ entry; the same sound on an effect that is kept stays. Fails when off: yes (with the sounds of left-out effects kept, the package holds the file).
    void odpSoundOfAnEffectLeftOutIsNotSaved()
    {
        QByteArray wav("RIFF");
        wav += QByteArray(4, '\x40') + "WAVEfmt " + QByteArray(1600, '\x10');
        const QMap<QString, QByteArray> parts{{QStringLiteral("Media/tone.wav"), wav}};
        const QString good = QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"x-width;x\" smil:keyTimes=\"0;1\"/>");
        const QString sixty = showPart() + good.repeated(60) + QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"") + QString(190, QLatin1Char(' ')) + QStringLiteral("1;x\" smil:keyTimes=\"0;1\"/>");
        const QString audio = QStringLiteral("<anim:audio smil:begin=\"0s\" xlink:href=\"Media/tone.wav\"/>");
        const QString sounded = customEffect(showPart() + good + audio);
        QString filler;
        for (int i = 0; i < 300; ++i) filler += customEffect(sixty);
        auto saved = [&](const Document &d, QMap<QString, QByteArray> *zip) {
            QString err;
            QStringList skipped;
            const QByteArray bytes = deck::exportOdp(d, false, &err, &skipped);
            return !bytes.isEmpty() && readZip(bytes, *zip, &err);
        };
        auto mediaEntries = [](const QMap<QString, QByteArray> &zip) {
            int n = 0;
            for (auto it = zip.cbegin(); it != zip.cend(); ++it) n += it.key().startsWith(QStringLiteral("Media/"));
            return n;
        };
        QStringList skipped;
        auto d = openWithEffects(sounded, &skipped, parts);
        QVERIFY(d);
        QCOMPARE(int(d->media.size()), 1);
        QMap<QString, QByteArray> zip;
        QVERIFY(saved(*d, &zip));
        QCOMPARE(mediaEntries(zip), 1);
        skipped.clear();
        d = openWithEffects(filler + customEffect(sixty + audio), &skipped, parts);   // (the last one is too large for what is left of the slide's share)
        QVERIFY(d);
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("fit in 4 MB")), qPrintable(skipped.join(QLatin1Char('\n'))));
        QVERIFY(d->media.isEmpty());
        zip.clear();
        QVERIFY(saved(*d, &zip));
        QCOMPARE(mediaEntries(zip), 0);
    }

    // The custom effects of a whole file are held to one total besides each slide's: slides that each fit their own share are kept until the file's total is reached, the rest are left
    // out and the open says so. Counted in bytes of the saved timing, not in time. Fails when off: yes (with no total, every slide keeps its effects).
    void odpCustomEffectsOfAWholeFileAreBounded()
    {
        const QString good = QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"x-width;x\" smil:keyTimes=\"0;1\"/>");
        const QString sixty = showPart() + good.repeated(60) + QStringLiteral("<anim:animate smil:dur=\"1s\" smil:targetElement=\"a\" smil:attributeName=\"x\" smil:values=\"") + QString(190, QLatin1Char(' ')) + QStringLiteral("1;x\" smil:keyTimes=\"0;1\"/>");
        auto slide = [&](int number, int effects) {
            QString timing;
            for (int i = 0; i < effects; ++i) timing += customEffect(sixty);
            return QStringLiteral("<draw:page draw:name=\"p%1\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\"><draw:custom-shape draw:id=\"a\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\">"
                                  "<draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape><anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\">"
                                  "<anim:par smil:begin=\"0s\">%2</anim:par></anim:par></anim:seq></anim:par></draw:page>").arg(number).arg(timing);
        };
        auto open = [&](int slides, int effects, QStringList *skipped) {
            QString body;
            for (int i = 0; i < slides; ++i) body += slide(i, effects);
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), body)), &err, skipped);
            if (!d) qWarning("%s", qPrintable(err));
            return d;
        };
        // One slide with 100 of them: how much timing that is, and that it is under the slide's own share.
        QStringList skipped;
        auto one = open(1, 100, &skipped);
        QVERIFY(one);
        const qint64 oneSlide = one->pages[0]->props.value(QStringLiteral("timingXml")).toString().size();
        QVERIFY2(oneSlide > (1 << 20) && oneSlide < (3 << 20), qPrintable(QString::number(oneSlide)));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        const int slides = int(deck::kMaxDeckCustomEffectBytes / oneSlide) + 3;
        skipped.clear();
        auto d = open(slides, 100, &skipped);
        QVERIFY(d);
        qint64 total = 0;
        int kept = 0;
        for (const auto &page : d->pages) {
            const qint64 size = page->props.value(QStringLiteral("timingXml")).toString().size();
            total += size;
            kept += size > 0;
        }
        QVERIFY2(total <= deck::kMaxDeckCustomEffectBytes + (1 << 20), qPrintable(QString::number(total)));
        QVERIFY2(kept >= 2 && kept < slides, qPrintable(QString::number(kept)));
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("come to more than 16 MB in this file")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // A motion path that also turns (more than one part) is not a standard path row: it is kept as it is written, saved by the app, and read back by the app, with nothing left out.
    // Fails when off: yes (with the fallback to a custom effect off, the effect is left out and counted).
    void odpMotionPathWithMorePartsSurvivesSaveAndOpen()
    {
        const QString effect = QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"motion-path\">"
                                              "<anim:animateMotion smil:dur=\"2s\" smil:fill=\"hold\" smil:targetElement=\"a\" svg:path=\"M 0 0 L 0.2 0.1 L 0.3 0.3\"/>"
                                              "<anim:animateTransform smil:dur=\"2s\" smil:fill=\"hold\" smil:targetElement=\"a\" smil:attributeName=\"transform\" svg:type=\"rotate\" smil:by=\"90\"/></anim:par>");
        QStringList skipped;
        auto d = openWithEffects(effect, &skipped);
        QVERIFY(d);
        deck::AnimSequence seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 1);
        QVERIFY(seq.effects[0].custom());
        QCOMPARE(seq.effects[0].cls, deck::EffectClass::MotionPath);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        auto back = deck::importOdp(bytes, &err, &skipped);
        QVERIFY2(back, qPrintable(err));
        seq = deck::readAnimations(*back->pages[0], back.get());
        QCOMPARE(int(seq.effects.size()), 1);
        QCOMPARE(seq.effects[0].cls, deck::EffectClass::MotionPath);
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // The writer holds a slide's motion paths to the same count: at it, all are saved and come back; past it the effect is left out and the save says so.
    void odpWritesAtMostAsManyMotionPathElementsAsItReads()
    {
        const int most = deck::kMaxMotionPathElements;
        for (int extra : {0, 1}) {
            auto d = deck::newPresentation();
            Page &slide = *d->pages[0];
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(20, 20, 60, 40);
            slide.items.push_back(s);
            const int number = deck::shapeNumber(slide, s->id);
            QString path = QStringLiteral("M 0 0");
            for (int i = 1; i < most + extra; ++i) path += (i % 2 ? QStringLiteral(" L 0.1 0.1") : QStringLiteral(" L 0.2 0.2"));
            const deck::EffectKind *kind = nullptr;
            for (const deck::EffectKind &k : deck::effectKinds())
                if (k.cls == deck::EffectClass::MotionPath && !kind) kind = &k;
            QVERIFY(kind);
            deck::AnimSequence seq;
            seq.add(deck::withDrawnPath(deck::makeAnim(*kind, number), path));
            QCOMPARE(int(seq.effects.size()), 1);
            deck::setAnimations(*d, slide, seq);
            QString err;
            QStringList skipped;
            const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
            QVERIFY2(!bytes.isEmpty(), qPrintable(err));
            const bool said = skipped.join(QLatin1Char('\n')).contains(QStringLiteral("animation effects that have no match"));
            auto back = deck::importOdp(bytes, &err);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(int(deck::readAnimations(*back->pages[0], back.get()).effects.size()), extra ? 0 : 1);
            QCOMPARE(said, extra == 1);
        }
    }

    // The effects that wait for a click on an object: a slide keeps at most deck::kMaxTriggers objects with them, each at most deck::kMaxTriggerEffects effects, and all together at most
    // deck::kMaxSlideTriggerEffects; what is past is left out and counted.
    void odpReadsClicksOnObjectsToTheSharedLimits()
    {
        const QString head = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">"), tail = QStringLiteral("</draw:page>");
        auto shapes = [](int n) {
            QString xml;
            for (int i = 0; i < n; ++i) xml += QStringLiteral("<draw:custom-shape draw:id=\"s%1\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>").arg(i);
            return xml;
        };
        const QString effect = QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-appear\"><anim:set smil:targetElement=\"s0\" smil:attributeName=\"visibility\" smil:to=\"visible\"/></anim:par>");
        auto clicks = [&](int objects, int effects) {
            QString out;
            for (int o = 0; o < objects; ++o) {
                out += QStringLiteral("<anim:seq presentation:node-type=\"interactive-sequence\"><anim:par smil:begin=\"s%1.click+0s\"><anim:par smil:begin=\"0s\">").arg(o);
                for (int e = 0; e < effects; ++e) out += effect;
                out += QStringLiteral("</anim:par></anim:par></anim:seq>");
            }
            return QStringLiteral("<anim:par presentation:node-type=\"timing-root\">") + out + QStringLiteral("</anim:par>");
        };
        auto open = [&](int objects, int effects, QStringList *skipped) {
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), head + shapes(std::max(objects, 1)) + clicks(objects, effects) + tail)), &err, skipped);
            if (!d) qWarning("%s", qPrintable(err));
            return d;
        };
        auto counts = [](const Document &d) {
            const deck::AnimSequence seq = deck::readAnimations(*d.pages[0], &d);
            return QPair<int, int>(int(seq.triggers.size()), seq.triggerEffects());
        };
        QStringList skipped;
        auto d = open(deck::kMaxTriggers, 1, &skipped);
        QVERIFY(d);
        QCOMPARE(counts(*d), (QPair<int, int>(deck::kMaxTriggers, deck::kMaxTriggers)));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        skipped.clear();
        d = open(deck::kMaxTriggers + 1, 1, &skipped);
        QVERIFY(d);
        QCOMPARE(counts(*d), (QPair<int, int>(deck::kMaxTriggers, deck::kMaxTriggers)));
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("1 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        skipped.clear();
        d = open(1, deck::kMaxTriggerEffects + 1, &skipped);
        QVERIFY(d);
        QCOMPARE(counts(*d), (QPair<int, int>(1, deck::kMaxTriggerEffects)));
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("1 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
        skipped.clear();
        d = open(deck::kMaxSlideTriggerEffects / deck::kMaxTriggerEffects + 1, deck::kMaxTriggerEffects, &skipped);
        QVERIFY(d);
        QCOMPARE(counts(*d).second, deck::kMaxSlideTriggerEffects);
        QVERIFY2(skipped.value(0).startsWith(QStringLiteral("200 animation effect")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // Effects on single paragraphs of a text, alone and on a click on an object, come back on the same paragraphs.
    void effectsOnSingleParagraphsComeBackThroughTheWindow()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Document &doc = *w.editor()->doc();
        int text = 0, button = 0;
        w.editor()->change(QStringLiteral("Add"), [&] {
            auto t = std::make_shared<TextItem>();
            t->rect = QRectF(20, 40, 300, 200);
            t->storyId = doc.createStory(QString());
            QTextCursor c(doc.storyDoc(t->storyId));
            c.insertText(QStringLiteral("First"));
            for (const char *more : {"Second", "Third", "Fourth"}) {
                c.insertBlock();
                c.insertText(QString::fromLatin1(more));
            }
            doc.pages[0]->items.push_back(t);
            text = deck::shapeNumber(*doc.pages[0], t->id);
            auto b = std::make_shared<ShapeItem>();
            b->rect = QRectF(20, 300, 60, 40);
            doc.pages[0]->items.push_back(b);
            button = deck::shapeNumber(*doc.pages[0], b->id);
        });
        auto onParagraphs = [&](const char *kind, int first, int last, deck::EffectStart start) {
            deck::Anim a = deck::makeAnim(QString::fromLatin1(kind), text);
            a.firstParagraph = first;
            a.lastParagraph = last;
            a.start = start;
            return a;
        };
        deck::AnimSequence seq;
        seq.add(onParagraphs("entr.fade", 0, 0, deck::EffectStart::OnClick));
        seq.add(onParagraphs("entr.fade", 1, 2, deck::EffectStart::OnClick));
        seq.add(onParagraphs("exit.fade", 3, 3, deck::EffectStart::AfterPrevious));
        deck::TriggerSeq on;
        on.shape = button;
        on.effects << onParagraphs("entr.appear", 2, 3, deck::EffectStart::OnClick);
        seq.triggers << on;
        w.editor()->change(QStringLiteral("Animate"), [&] { deck::setAnimations(doc, *doc.pages[0], seq); });
        auto model = [](const Document &d) {
            QStringList m;
            const deck::AnimSequence got = deck::readAnimations(*d.pages[0], &d);
            for (const deck::Anim &a : got.effects) m << QStringLiteral("main|%1|%2|%3|start %4|paragraphs %5-%6|shape %7").arg(a.kind, a.variant).arg(a.duration).arg(int(a.start)).arg(a.firstParagraph).arg(a.lastParagraph).arg(a.shape > 0);
            for (const deck::TriggerSeq &t : got.triggers)
                for (const deck::Anim &a : t.effects) m << QStringLiteral("click|%1|%2|%3|start %4|paragraphs %5-%6|shape %7").arg(a.kind, a.variant).arg(a.duration).arg(int(a.start)).arg(a.firstParagraph).arg(a.lastParagraph).arg(a.shape > 0);
            return m;
        };
        const QStringList before = model(doc);
        QCOMPARE(int(before.size()), 4);
        QStringList seenLost;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
            seenLost = a.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        const QString path = dir.filePath(QStringLiteral("p.odp"));
        QVERIFY(w.saveTo(path));
        QVERIFY2(!seenLost.join(QLatin1Char('\n')).contains(QStringLiteral("some animations")), qPrintable(seenLost.join(QLatin1Char('\n'))));
        QString err;
        QStringList notes;
        auto back = deck::importOdp(fileBytes(path), &err, &notes);
        QVERIFY2(back, qPrintable(err));
        QVERIFY2(!notes.join(QLatin1Char('\n')).contains(QStringLiteral("animation effect")), qPrintable(notes.join(QLatin1Char('\n'))));
        QCOMPARE(model(*back), before);
    }

    // The forms the other suite writes for the same things: a path with no spaces, relative and smooth curves, the smoothness on the effect itself, and the click named on the sequence.
    void odpReadsMotionPathsAndClicksAsTheOtherSuiteWritesThem()
    {
        const QString shapes = QStringLiteral("<draw:custom-shape draw:id=\"id1\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>"
                                              "<draw:custom-shape draw:id=\"id2\" svg:x=\"5cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        const QString path = QStringLiteral("M0.04-0.0087c0.0768 0 0.1392 0.0403 0.1392 0.09s-0.0624 0.09-0.1392 0.09-0.1392-0.0403-0.1392-0.09");
        const QString effect = QStringLiteral("<anim:par smil:begin=\"0s\" smil:fill=\"hold\" smil:accelerate=\"0.5\" smil:decelerate=\"0.5\" smil:repeatCount=\"2\" presentation:node-type=\"with-previous\" presentation:preset-class=\"motion-path\" "
                                              "presentation:preset-id=\"ooo-motionpath-circle\"><anim:animateMotion smil:dur=\"2s\" smil:fill=\"hold\" smil:targetElement=\"id1\" svg:path=\"") + path + QStringLiteral("\"/></anim:par>");
        const QString clicked = QStringLiteral("<anim:seq smil:begin=\"id2.click\" presentation:node-type=\"interactive-sequence\"><anim:par smil:begin=\"0s\"><anim:par smil:begin=\"0s\">") + effect + QStringLiteral("</anim:par></anim:par></anim:seq>");
        const QString body = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + effect +
                             QStringLiteral("</anim:par></anim:par></anim:seq>") + clicked + QStringLiteral("</anim:par>");
        QString err;
        QStringList skipped;
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + shapes + body + QStringLiteral("</draw:page>"))), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        const deck::AnimSequence seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 1);
        QCOMPARE(int(seq.triggers.size()), 1);
        QCOMPARE(int(seq.triggers[0].effects.size()), 1);
        const deck::Anim &a = seq.effects[0];
        QCOMPARE(int(a.cls), int(deck::EffectClass::MotionPath));
        QCOMPARE(int(a.start), int(deck::EffectStart::WithPrevious));
        QCOMPARE(a.duration, 2000);
        QVERIFY(seq.triggers[0].shape != a.shape);
        const deck::Timeline tl = deck::timelineOf(*d->pages[0]);
        QCOMPARE(int(tl.triggers.size()), 1);
        QCOMPARE(tl.steps.value(0).effects.value(0).repeat, 2.0);
        // The path: a move, then curves (three elements each).
        QPainterPath got;
        for (const deck::Step &st : tl.steps)
            for (const deck::Effect &e : st.effects)
                for (const deck::Behavior &b : e.behaviors)
                    if (b.kind == deck::Behavior::Kind::Motion) got = b.path;
        QCOMPARE(got.elementCount(), 1 + 3 * 3);
        QVERIFY(qAbs(got.elementAt(0).x - 0.04) < 1e-9 && qAbs(got.elementAt(0).y + 0.0087) < 1e-9);
        QVERIFY(qAbs(got.elementAt(3).x - (0.04 + 0.1392)) < 1e-9);
    }

    // Every variant of every effect the ribbon offers: saved as an .odp through the window and opened again, it is the same effect, or the save said it
    // would not come back and the opening counted it. The table is walked, so a new effect is held to the same.
    void everyEffectVariantComesBackOrIsListedAndCounted()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Document &doc = *w.editor()->doc();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(20, 20, 60, 40);
        w.editor()->change(QStringLiteral("Add"), [&] { doc.pages[0]->items.push_back(shape); });
        const int number = deck::shapeNumber(*doc.pages[0], shape->id);
        QStringList seenLost;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
            seenLost = a.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        auto line = [](const deck::Anim &a) {
            return QStringLiteral("%1|%2|%3|start %4|%5 ms|delay %6|rewind %7|amount %8|repeat %9").arg(a.kind, a.variant).arg(int(a.cls)).arg(int(a.start)).arg(a.duration).arg(a.delay).arg(a.rewind).arg(a.amount).arg(a.repeat);
        };
        const QString path = dir.filePath(QStringLiteral("every.odp"));
        int checked = 0, equal = 0, listed = 0;
        QStringList other;
        for (const deck::EffectKind &kind : deck::effectKinds()) {
            for (const deck::EffectVariant &v : kind.variants) {
                deck::Anim a = deck::makeAnim(kind, number);
                a.variant = v.key;
                deck::AnimSequence seq;
                seq.add(a);
                w.editor()->change(QStringLiteral("Animate"), [&] { deck::setAnimations(doc, *doc.pages[0], seq); });
                const QString before = line(deck::readAnimations(*doc.pages[0], &doc).effects.value(0));
                jp::lossyForgetAll();
                seenLost.clear();
                QVERIFY2(w.saveTo(path), qPrintable(kind.id + QLatin1Char('/') + v.key));
                const bool saidAtSave = seenLost.join(QLatin1Char('\n')).contains(QStringLiteral("some animations"));
                QString err;
                QStringList notes;
                auto back = deck::importOdp(fileBytes(path), &err, &notes);
                QVERIFY2(back, qPrintable(err));
                const deck::AnimSequence got = deck::readAnimations(*back->pages[0], back.get());
                const bool same = got.effects.size() == 1 && line(got.effects[0]) == before;
                const bool counted = notes.join(QLatin1Char('\n')).contains(QStringLiteral("1 animation effect"));
                ++checked;
                if (same && !saidAtSave && !counted) ++equal;
                else if (!same && saidAtSave && counted && got.effects.isEmpty()) ++listed;
                else other << QStringLiteral("%1/%2: %3 -> %4 (said at save %5, counted at opening %6)").arg(kind.id, v.key, before, got.effects.isEmpty() ? QStringLiteral("none") : line(got.effects[0])).arg(saidAtSave).arg(counted);
            }
        }
        QVERIFY2(other.isEmpty(), qPrintable(other.join(QLatin1Char('\n'))));
        QCOMPARE(equal + listed, checked);
        QVERIFY(checked >= 186);
        // (every way of every kind comes back now, motion paths included: the effects that are listed at save are the ones with no standard form, tried in theOdpSaveListSaysEachThingOnlyWhenTheDeckHasIt)
        QVERIFY(equal > 0);
    }

    // The list a save in the open presentation format shows: each sentence is there for a deck that has the thing, and not for one that has not.
    void theOdpSaveListSaysEachThingOnlyWhenTheDeckHasIt()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QStringList seen;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
            seen = a.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        // The list a deck gets, after `setup` has made it so.
        auto listOf = [&](const std::function<void(Document &, Page &, int)> &setup) {
            jp::lossyForgetAll();
            seen.clear();
            DeckWindow w;
            Document &doc = *w.editor()->doc();
            w.editor()->change(QStringLiteral("Add"), [&] {
                deck::addSlide(doc, *deck::layoutOfType(doc, QStringLiteral("blank")));
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(20, 20, 60, 40);
                doc.pages[0]->items.push_back(s);
            });
            Page &slide = *doc.pages[0];
            const int number = deck::shapeNumber(slide, slide.items.back()->id);
            w.editor()->change(QStringLiteral("Set up"), [&] { setup(doc, slide, number); });
            if (!w.saveTo(dir.filePath(QStringLiteral("list.odp")))) return QStringLiteral("SAVE FAILED");
            return seen.join(QLatin1Char('\n'));
        };
        auto animate = [](Document &doc, Page &slide, int number, const QString &id) {
            deck::AnimSequence seq;
            seq.add(deck::makeAnim(id, number));
            deck::setAnimations(doc, slide, seq);
        };
        auto show = [](Document &doc, Page &slide, const std::function<void(deck::ShowSettings &)> &change) {
            deck::ShowSettings s;
            change(s);
            deck::setShowSettings(doc, s);
        };
        // A path of its own (drawn), alone, or with a turn beside it, as another program's file can hold.
        auto drawnPath = [](Document &d, Page &p, int n, bool turns) {
            const deck::EffectKind *kind = nullptr;
            for (const deck::EffectKind &k : deck::effectKinds())
                if (k.cls == deck::EffectClass::MotionPath && !kind) kind = &k;
            deck::Anim a = deck::withDrawnPath(deck::makeAnim(*kind, n), QStringLiteral("M 0 0 L 0.1 0.2"));
            if (turns)
                a.xml.replace(QStringLiteral("</p:animMotion>"), QStringLiteral("</p:animMotion><p:animRot by=\"21600000\"><p:cBhvr><p:cTn id=\"99\" dur=\"500\" fill=\"hold\"/><p:tgtEl><p:spTgt spid=\"%1\"/></p:tgtEl>"
                                                                                  "<p:attrNameLst><p:attrName>r</p:attrName></p:attrNameLst></p:cBhvr></p:animRot>").arg(n));
            deck::AnimSequence seq;
            seq.add(a);
            deck::setAnimations(d, p, seq);
        };
        const QStringList sentences = {QStringLiteral("some animations"), QStringLiteral("color of the pen"), QStringLiteral("laser pointer"), QStringLiteral("play narration"), QStringLiteral("scroll bar"),
                                       QStringLiteral("Sections can't be saved"), QStringLiteral("last slide of the range")};
        struct Case {
            QString what;
            QString sentence;   // the one it must have, and no other of the sentences
            std::function<void(Document &, Page &, int)> setup;
        };
        const QVector<Case> cases = {
            // (these come back from an .odp now: the list says nothing of them, nor of a pen color, a laser color, narration, or the scroll bar)
            {QStringLiteral("a motion path"), QString(), [&](Document &d, Page &p, int n) { animate(d, p, n, QStringLiteral("path.lines")); }},
            {QStringLiteral("an effect of a kind with no standard form"), sentences[0], [&](Document &d, Page &p, int n) {
                 QString timing = animTiming(animSteps({animFadeIn(n, 500, "clickEffect", 0, -1)}));
                 timing.replace(QStringLiteral("presetID=\"10\""), QStringLiteral("presetID=\"999\""));
                 p.props[QStringLiteral("timingXml")] = timing;
             }},
            {QStringLiteral("a path of its own that only moves"), QString(), [&](Document &d, Page &p, int n) { drawnPath(d, p, n, false); }},
            {QStringLiteral("a path of its own that also turns"), sentences[0], [&](Document &d, Page &p, int n) { drawnPath(d, p, n, true); }},
            {QStringLiteral("a custom effect among those a click on an object starts"), sentences[0], [&](Document &d, Page &p, int n) {
                 QString fade = animFadeIn(n, 500);
                 fade.replace(QStringLiteral("presetID=\"10\""), QStringLiteral("presetID=\"999\""));
                 p.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), {{n, fade}});
             }},
            {QStringLiteral("an effect on one paragraph"), QString(), [&](Document &d, Page &p, int n) {
                 auto &shape = static_cast<ShapeItem &>(*p.items.back());
                 shape.storyId = d.createStory();
                 d.storyDoc(shape.storyId)->setPlainText(QStringLiteral("one\ntwo"));
                 p.props[QStringLiteral("timingXml")] = animTiming(animSteps({animFadeIn(n, 500, "clickEffect", 0, 0)}));
             }},
            {QStringLiteral("an effect that waits for a click on an object"), QString(), [&](Document &d, Page &p, int n) { p.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), {{n, animFadeIn(n, 500)}}); }},
            {QStringLiteral("a pen color"), QString(), [&](Document &d, Page &p, int) { show(d, p, [](deck::ShowSettings &s) { s.penColor = QColor(0, 0, 255); }); }},
            {QStringLiteral("a laser color"), QString(), [&](Document &d, Page &p, int) { show(d, p, [](deck::ShowSettings &s) { s.laserColor = QColor(0, 255, 0); }); }},
            {QStringLiteral("narration"), QString(), [&](Document &d, Page &p, int) { show(d, p, [](deck::ShowSettings &s) { s.narration = true; }); }},
            {QStringLiteral("no scroll bar"), QString(), [&](Document &d, Page &p, int) { show(d, p, [](deck::ShowSettings &s) { s.scrollbar = false; }); }},
            {QStringLiteral("a section"), sentences[5], [&](Document &d, Page &p, int) { deck::addSection(d, 0, QStringLiteral("Opening")); }},
            {QStringLiteral("a range that ends early"), sentences[6], [&](Document &d, Page &p, int) { show(d, p, [](deck::ShowSettings &s) { s.slides = deck::ShowSettings::Slides::Range; s.from = 1; s.to = 1; }); }},
        };
        // Standard effects and every other setting of the show are kept, and say nothing.
        const QString plain = listOf([&](Document &d, Page &p, int n) {
            animate(d, p, n, QStringLiteral("entr.fade"));
            show(d, p, [](deck::ShowSettings &s) { s.type = deck::ShowSettings::Type::Kiosk; s.loop = true; s.animation = false; });
        });
        for (const QString &sentence : sentences) QVERIFY2(!plain.contains(sentence), qPrintable(sentence + QStringLiteral(" in: ") + plain));
        for (const Case &c : cases) {
            const QString list = listOf(c.setup);
            for (const QString &sentence : sentences) QVERIFY2(list.contains(sentence) == (sentence == c.sentence), qPrintable(c.what + QStringLiteral(" / ") + sentence + QStringLiteral(" in: ") + list));
        }
    }

    // What the other suite's file holds that has no match here is told at opening, never read as something it is not: a sound that is not in the file (the effect is kept without it), and a click on an object
    // that is not on the slide (each effect it starts counts). What has a match is read: text by word, hiding the object after the effect, and at the next click.
    void effectsWithAMissingSoundAndOnAMissingObjectAreToldAtOpening()
    {
        const QString shapes = QStringLiteral("<draw:custom-shape draw:id=\"id1\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        const QString show = QStringLiteral("<anim:set smil:begin=\"0s\" smil:dur=\"0.001s\" smil:fill=\"hold\" smil:targetElement=\"id1\" smil:attributeName=\"visibility\" smil:to=\"visible\"/>"
                                            "<anim:transitionFilter smil:dur=\"0.5s\" smil:targetElement=\"id1\" smil:type=\"fade\" smil:subtype=\"crossfade\"/>");
        const QString hidden = QStringLiteral("<anim:set %1 smil:dur=\"1s\" smil:fill=\"hold\" smil:targetElement=\"id1\" smil:attributeName=\"visibility\" smil:to=\"hidden\"/>");
        auto fade = [&](const QString &inner) {
            return QStringLiteral("<anim:par smil:begin=\"0s\" smil:fill=\"hold\" presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-fade-in\">") + inner + QStringLiteral("</anim:par>");
        };
        const QString byWord = fade(QStringLiteral("<anim:iterate smil:targetElement=\"id1\" anim:iterate-type=\"by-word\" anim:iterate-interval=\"0.1s\">") + show + QStringLiteral("</anim:iterate>"));
        const QString sound = fade(show + QStringLiteral("<anim:audio smil:begin=\"0s\" xlink:href=\"Bell.wav\" anim:audio-level=\"1\"/>"));
        const QString plain = fade(show), hideAfter = fade(show + hidden.arg(QStringLiteral("smil:begin=\"1s\""))), hideOnClick = fade(show + hidden.arg(QString()));
        const QString main = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">");
        const QString close = QStringLiteral("</anim:par></anim:par></anim:seq>");
        const QString page = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">");
        auto open = [&](const QString &body, QStringList *notes) {
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page + shapes + body + QStringLiteral("</draw:page>"))), &err, notes);
            return d;
        };
        QStringList notes;
        auto d = open(main + byWord + sound + plain + hideAfter + hideOnClick + close + QStringLiteral("</anim:par>"), &notes);
        QVERIFY(d);
        const deck::AnimSequence seq = deck::readAnimations(*d->pages[0], d.get());
        // The effect by word is read as one (its time a fifth of the effect's half second), the one whose sound is not in the file is kept with no sound and the notes say so.
        QCOMPARE(int(seq.effects.size()), 5);
        QVERIFY2(!notes.join(QLatin1Char('\n')).contains(QStringLiteral("were left out")), qPrintable(notes.join(QLatin1Char('\n'))));
        QVERIFY2(notes.join(QLatin1Char('\n')).contains(QStringLiteral("sounds of animation effects could not be read")), qPrintable(notes.join(QLatin1Char('\n'))));
        QCOMPARE(int(seq.effects[0].textBuild), int(deck::TextBuild::ByWord));
        QCOMPARE(seq.effects[0].textDelay, 20);
        QCOMPARE(int(seq.effects[1].sound), int(deck::SoundKind::None));
        QCOMPARE(int(seq.effects[2].after), int(deck::AfterEffect::None));
        QCOMPARE(int(seq.effects[3].after), int(deck::AfterEffect::Hide));
        QCOMPARE(int(seq.effects[4].after), int(deck::AfterEffect::HideOnNextClick));
        // Three effects started by a click on an object the slide does not have: three are left out.
        notes.clear();
        auto d2 = open(main + plain + close + QStringLiteral("<anim:seq smil:begin=\"id9.click\" presentation:node-type=\"interactive-sequence\"><anim:par smil:begin=\"0s\"><anim:par smil:begin=\"0s\">") + plain + plain + plain +
                           QStringLiteral("</anim:par></anim:par></anim:seq></anim:par>"),
                       &notes);
        QVERIFY(d2);
        QCOMPARE(int(deck::readAnimations(*d2->pages[0], d2.get()).effects.size()), 1);
        QVERIFY2(notes.join(QLatin1Char('\n')).contains(QStringLiteral("3 animation effect")), qPrintable(notes.join(QLatin1Char('\n'))));
    }

    // Hiding the object after its effect, or at the next click, is saved in an .odp and comes back, for a standard effect and a path.
    void hidingAfterAnEffectComesBackThroughTheWindow()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        Document &doc = *w.editor()->doc();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(20, 20, 60, 40);
        w.editor()->change(QStringLiteral("Add"), [&] { doc.pages[0]->items.push_back(shape); });
        const int number = deck::shapeNumber(*doc.pages[0], shape->id);
        const deck::EffectKind *pathKind = nullptr;
        for (const deck::EffectKind &k : deck::effectKinds())
            if (k.cls == deck::EffectClass::MotionPath && !pathKind) pathKind = &k;
        QVERIFY(pathKind);
        deck::AnimSequence seq;
        for (deck::AfterEffect after : {deck::AfterEffect::Hide, deck::AfterEffect::HideOnNextClick}) {
            deck::Anim fade = deck::makeAnim(QStringLiteral("entr.fade"), number);
            fade.after = after;
            seq.add(fade);
            deck::Anim path = deck::makeAnim(*pathKind, number);
            path.after = after;
            seq.add(path);
            deck::Anim own = deck::makeAnim(*pathKind, number);
            own.after = after;
            seq.add(deck::withDrawnPath(own, QStringLiteral("M 0 0 L 0.1 0.2")));
        }
        w.editor()->change(QStringLiteral("Animate"), [&] { deck::setAnimations(doc, *doc.pages[0], seq); });
        // What each effect does to its object when it is over, as the show would play it (a path of its own keeps its hiding in the timing).
        auto model = [](const Document &d) {
            QStringList m;
            for (const deck::Anim &a : deck::readAnimations(*d.pages[0], &d).effects) m << QStringLiteral("%1|%2|custom %3|after %4").arg(a.kind, a.variant).arg(a.custom()).arg(int(a.after));
            const deck::Timeline tl = deck::timelineOf(*d.pages[0]);
            for (const deck::Step &st : tl.steps)
                for (const deck::Effect &e : st.effects) {
                    int hides = 0;
                    for (const deck::Behavior &b : e.behaviors) hides += b.afterwards;
                    m << QStringLiteral("hide next %1|hides when over %2").arg(e.hideOnNextClick).arg(hides);
                }
            return m;
        };
        const QStringList before = model(doc);
        QVERIFY2(before.join(QLatin1Char('\n')).contains(QStringLiteral("hide next 1|hides when over 0")) && before.join(QLatin1Char('\n')).contains(QStringLiteral("hide next 0|hides when over 1")), qPrintable(before.join(QLatin1Char('\n'))));
        QStringList seenLost;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
            seenLost = a.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        const QString path = dir.filePath(QStringLiteral("hide.odp"));
        QVERIFY(w.saveTo(path));
        QVERIFY2(!seenLost.join(QLatin1Char('\n')).contains(QStringLiteral("animation")), qPrintable(seenLost.join(QLatin1Char('\n'))));
        QString err;
        QStringList notes;
        auto back = deck::importOdp(fileBytes(path), &err, &notes);
        QVERIFY2(back, qPrintable(err));
        QVERIFY2(!notes.join(QLatin1Char('\n')).contains(QStringLiteral("animation effect")), qPrintable(notes.join(QLatin1Char('\n'))));
        QCOMPARE(model(*back), before);
    }

    // An effect that starts after, with, or on a click, with a delay, after an effect that appears or disappears at once: each way to start and each delay comes back as it was (the 1 ms the instant effect lasts is not a wait).
    void aDelayAfterAnInstantEffectComesBackExactlyInTheOpenFormat()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(20, 20, 60, 40);
        slide.items.push_back(s);
        const int number = deck::shapeNumber(slide, s->id);
        for (const char *instant : {"entr.appear", "exit.disappear"})
            for (deck::EffectStart start : {deck::EffectStart::OnClick, deck::EffectStart::WithPrevious, deck::EffectStart::AfterPrevious})
                for (int delay : {1, 100, 250, 5000}) {
                    deck::AnimSequence seq;
                    seq.add(deck::makeAnim(QString::fromLatin1(instant), number));
                    deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), number);
                    a.start = start;
                    a.delay = delay;
                    seq.add(a);
                    deck::setAnimations(*d, slide, seq);
                    QString err;
                    const QByteArray bytes = deck::exportOdp(*d, false, &err);
                    QVERIFY2(!bytes.isEmpty(), qPrintable(err));
                    auto back = deck::importOdp(bytes, &err);
                    QVERIFY2(back, qPrintable(err));
                    const deck::AnimSequence got = deck::readAnimations(*back->pages[0], back.get());
                    const QString what = QStringLiteral("%1, start %2, delay %3").arg(QLatin1String(instant)).arg(int(start)).arg(delay);
                    QVERIFY2(got.effects.size() == 2, qPrintable(what));
                    QVERIFY2(int(got.effects[1].start) == int(start), qPrintable(what));
                    QVERIFY2(got.effects[1].delay == delay, qPrintable(what + QStringLiteral(" came back as ") + QString::number(got.effects[1].delay)));
                }
    }

    // Numbers after a close with no letter in front of them are not a path this reads: the effect is left out and counted. A path that ends with a close is read.
    void aMotionPathWithNumbersAfterACloseIsLeftOutAndCounted()
    {
        const QString shapes = QStringLiteral("<draw:custom-shape draw:id=\"id1\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        auto open = [&](const QString &path, QStringList *notes) {
            const QString effect = QStringLiteral("<anim:par smil:begin=\"0s\" smil:fill=\"hold\" presentation:node-type=\"on-click\" presentation:preset-class=\"motion-path\"><anim:animateMotion smil:dur=\"2s\" smil:fill=\"hold\" "
                                                  "smil:targetElement=\"id1\" svg:path=\"%1\"/></anim:par>").arg(path);
            const QString body = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + effect +
                                 QStringLiteral("</anim:par></anim:par></anim:seq></anim:par>");
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + shapes + body +
                                                                          QStringLiteral("</draw:page>"))), &err, notes);
            return d ? int(deck::readAnimations(*d->pages[0], d.get()).effects.size()) : -1;
        };
        QStringList notes;
        QCOMPARE(open(QStringLiteral("M 0 0 L 0.1 0.2 Z"), &notes), 1);
        QVERIFY2(notes.isEmpty(), qPrintable(notes.join(QLatin1Char('\n'))));
        QCOMPARE(open(QStringLiteral("M 0 0 L 0.1 0.2 Z 0.5 0.5 0.6 0.6"), &notes), 0);
        QVERIFY2(notes.join(QLatin1Char('\n')).contains(QStringLiteral("1 animation effect")), qPrintable(notes.join(QLatin1Char('\n'))));
    }

    // A motion path of its own is made once from what the file says: the work counted is the XML the DOM parser was handed (each path used to be written as XML and parsed again, a few thousand bytes for each).
    void theMotionPathsOfASlideAreNotEachParsedAgain()
    {
        const QString shapes = QStringLiteral("<draw:custom-shape draw:id=\"id1\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        QString effects;
        for (int i = 1; i <= 1500; ++i)
            effects += QStringLiteral("<anim:par smil:begin=\"0s\" smil:fill=\"hold\" presentation:node-type=\"with-previous\" presentation:preset-class=\"motion-path\"><anim:animateMotion smil:dur=\"2s\" smil:fill=\"hold\" "
                                      "smil:targetElement=\"id1\" svg:path=\"M 0 0 L 0.%1 0.2\"/></anim:par>").arg(i + 1000);
        const QString body = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + effects +
                             QStringLiteral("</anim:par></anim:par></anim:seq></anim:par>");
        const QString content = odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + shapes + body + QStringLiteral("</draw:page>"));
        const QByteArray zip = odptest::odpZip(content);
        QString err;
        const qint64 handed = jp::office::xmlBytesParsedByTheDomForTest();
        auto d = deck::importOdp(zip, &err);
        QVERIFY2(d, qPrintable(err));
        const qint64 parsed = jp::office::xmlBytesParsedByTheDomForTest() - handed;
        const deck::AnimSequence got = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(got.effects.size()), 1500);
        // Each path is a kept effect, whose time nodes are numbered afresh when it is put in the slide (one parse of its XML); making it from the file's words took a second parse of the same size.
        qint64 kept = 0;
        for (const deck::Anim &a : got.effects) kept += a.xml.toUtf8().size();
        QVERIFY(kept > 100000);
        QVERIFY2(parsed < content.toUtf8().size() + kept * 3 / 2 + 50000, qPrintable(QStringLiteral("%1 bytes parsed, content %2, the effects %3").arg(parsed).arg(content.toUtf8().size()).arg(kept)));
    }

    // One comment, then replies past what a thread keeps, then comments the slide's limit cuts off: the work stops at the 4,000th annotation.
    void odpReadsAtMostFourThousandAnnotationsOfASlide()
    {
        const QString head = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">"), tail = QStringLiteral("</draw:page>");
        auto open = [&](const QString &body, QStringList *skipped) {
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), head + body + tail)), &err, skipped);
            if (!d) qWarning("%s", qPrintable(err));
            return d;
        };
        // Annotations: one comment, then replies past what one thread keeps, then comments the slide's limit cuts off.
        QString notes = QStringLiteral("<office:annotation svg:x=\"1cm\" svg:y=\"1cm\"><text:p>first</text:p></office:annotation>");
        for (int i = 1; i < 4000; ++i) notes += QStringLiteral("<office:annotation xmlns:jo=\"urn:jeffoffice:names:extension:1.0\" jo:reply=\"true\" svg:x=\"1cm\" svg:y=\"1cm\"><text:p>r</text:p></office:annotation>");
        for (int i = 0; i < 5; ++i) notes += QStringLiteral("<office:annotation svg:x=\"1cm\" svg:y=\"1cm\"><text:p>past</text:p></office:annotation>");
        QStringList skipped;
        auto d = open(notes, &skipped);
        QVERIFY(d);
        QCOMPARE(int(comments::commentsOf(*d->pages[0]).size()), 1);   // (the five after the 4,000th are not read)
        QCOMPARE(int(comments::commentsOf(*d->pages[0])[0].replies.size()), comments::kMaxReplies);
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("first 4000 comments and replies of a slide")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // A slide of more than 2,000 effects reads exactly 2,000.
    void odpReadsAtMostTwoThousandEffectsOfASlide()
    {
        const QString head = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">"), tail = QStringLiteral("</draw:page>");
        const QString shapeXml = QStringLiteral("<draw:custom-shape draw:id=\"a\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        const QString known = QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-appear\"><anim:set smil:targetElement=\"a\" smil:attributeName=\"visibility\" smil:to=\"visible\"/></anim:par>");
        auto timing = [](const QString &inner) {
            return QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + inner + QStringLiteral("</anim:par></anim:par></anim:seq></anim:par>");
        };
        auto open = [&](const QString &body, QStringList *skipped) {
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), head + body + tail)), &err, skipped);
            if (!d) qWarning("%s", qPrintable(err));
            return d;
        };
        // Effects: a slide of more than 2,000 reads exactly 2,000.
        QString many;
        for (int i = 0; i < 2100; ++i) many += known;
        QStringList skipped;
        auto d = open(shapeXml + timing(many), &skipped);
        QVERIFY(d);
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 2000);
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("more animation than 2000")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // Of 50,000 empty nodes and then effects, the effects after the 50,000th node are not read.
    void odpReadsAtMostFiftyThousandTimingNodes()
    {
        const QString head = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">"), tail = QStringLiteral("</draw:page>");
        const QString shapeXml = QStringLiteral("<draw:custom-shape draw:id=\"a\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        const QString known = QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-appear\"><anim:set smil:targetElement=\"a\" smil:attributeName=\"visibility\" smil:to=\"visible\"/></anim:par>");
        auto timing = [](const QString &inner) {
            return QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + inner + QStringLiteral("</anim:par></anim:par></anim:seq></anim:par>");
        };
        auto open = [&](const QString &body, QStringList *skipped) {
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), head + body + tail)), &err, skipped);
            if (!d) qWarning("%s", qPrintable(err));
            return d;
        };
        // Nodes: of 50,000 empty nodes and then effects, none of the effects after the 50,000th is read (the three before the count ran out are).
        QString filler;
        for (int i = 0; i < 49990; ++i) filler += QStringLiteral("<anim:par/>");
        QStringList skipped;
        auto d = open(shapeXml + timing(filler + known + known + known + known + known + known + known + known), &skipped);
        QVERIFY(d);
        const int read = int(deck::readAnimations(*d->pages[0], d.get()).effects.size());
        QVERIFY2(read >= 1 && read <= 5, qPrintable(QString::number(read)));
    }

    // Every way the show can play that the format holds: saved as an .odp through the window's path and opened again, how it plays is the same.
    void everyWayTheShowPlaysComesBackInTheOpenFormat()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        int checked = 0;
        for (auto type : {deck::ShowSettings::Type::Speaker, deck::ShowSettings::Type::Individual, deck::ShowSettings::Type::Kiosk})
            for (bool loop : {false, true})
                for (bool animation : {false, true})
                    for (bool timings : {false, true})
                        for (auto which : {deck::ShowSettings::Slides::All, deck::ShowSettings::Slides::Range, deck::ShowSettings::Slides::Custom}) {
                            auto d = deck::newPresentation();
                            deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
                            deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
                            deck::setCustomShows(*d, {deck::CustomShow{0, QStringLiteral("Mine"), {d->pages[2]->id, d->pages[1]->id}}});
                            deck::ShowSettings s;
                            s.type = type;
                            s.loop = loop;
                            s.animation = animation;
                            s.useTimings = timings;
                            s.slides = which;
                            if (which == deck::ShowSettings::Slides::Range) s.from = 2, s.to = 3;
                            if (which == deck::ShowSettings::Slides::Custom) s.customShow = 0;
                            deck::setShowSettings(*d, s);
                            const QString path = dir.filePath(QStringLiteral("show.odp"));
                            QString err;
                            QVERIFY2(deck::saveAnyPresentationFile(*d, path, &err), qPrintable(err));
                            auto back = deck::importAnyPresentationFile(path, &err);
                            QVERIFY2(back, qPrintable(err));
                            const deck::ShowSettings got = deck::showSettingsOf(*back), was = deck::showSettingsOf(*d);
                            const QString what = QStringLiteral("type %1 loop %2 animation %3 timings %4 slides %5").arg(int(type)).arg(loop).arg(animation).arg(timings).arg(int(which));
                            QVERIFY2(got.type == was.type && got.looping() == was.looping() && got.usesTimings() == was.usesTimings() && got.animation == was.animation && got.slides == was.slides && got.from == was.from && got.to == was.to, qPrintable(what));
                            if (which == deck::ShowSettings::Slides::Custom) QCOMPARE(deck::customShowById(deck::customShowsOf(*back), got.customShow)->name, QStringLiteral("Mine"));
                            ++checked;
                        }
        QCOMPARE(checked, 72);
    }

    // The pen color, the laser pointer color, narration, the scroll bar, a kiosk that does not loop or ignores timings, and the format's own settings
    // the show has no feature for come back through the app's own save and open, and a second save writes the same settings again.
    void everyShowSettingOfTheOpenFormatComesBackThroughTheAppsSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto d = deck::newPresentation();
        deck::ShowSettings s;
        s.type = deck::ShowSettings::Type::Individual;
        s.penColor = QColor(0x12, 0x34, 0xab);
        s.laserColor = QColor(0x00, 0xc8, 0x40);
        s.narration = true;
        s.scrollbar = false;
        deck::setShowSettings(*d, s);
        d->appData[QLatin1String(deck::kOdpShowKeptKey)] = QJsonObject{{"mouse-as-pen", true}, {"show-logo", false}, {"stay-on-top", true}};
        QString err;
        const QString first = dir.filePath(QStringLiteral("one.odp")), second = dir.filePath(QStringLiteral("two.odp"));
        QVERIFY2(deck::saveAnyPresentationFile(*d, first, &err), qPrintable(err));
        auto back = deck::importAnyPresentationFile(first, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(deck::showSettingsOf(*back), deck::showSettingsOf(*d));
        QCOMPARE(back->appData.value(QLatin1String(deck::kOdpShowKeptKey)).toObject(), d->appData.value(QLatin1String(deck::kOdpShowKeptKey)).toObject());
        QVERIFY2(deck::saveAnyPresentationFile(*back, second, &err), qPrintable(err));
        for (const QString &path : {first, second}) {
            QMap<QString, QByteArray> zip;
            QVERIFY(readZip(fileBytes(path), zip, &err));
            const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
            for (const QString &want : {QStringLiteral("jo:pen-color=\"#1234ab\""), QStringLiteral("jo:laser-color=\"#00c840\""), QStringLiteral("jo:narration=\"true\""), QStringLiteral("jo:scrollbar=\"false\""),
                                        QStringLiteral("presentation:mouse-as-pen=\"true\""), QStringLiteral("presentation:show-logo=\"false\""), QStringLiteral("presentation:stay-on-top=\"true\"")})
                QVERIFY2(content.contains(want), qPrintable(want));
            QVERIFY(!content.contains(QStringLiteral("presentation:mouse-visible")));
        }
        // A kiosk that does not loop and moves on by hand, and one that does both, come back as they were.
        for (bool loop : {false, true})
            for (bool timings : {false, true}) {
                auto k = deck::newPresentation();
                deck::ShowSettings ks;
                ks.type = deck::ShowSettings::Type::Kiosk;
                ks.loop = loop;
                ks.useTimings = timings;
                deck::setShowSettings(*k, ks);
                QVERIFY2(deck::saveAnyPresentationFile(*k, first, &err), qPrintable(err));
                auto kb = deck::importAnyPresentationFile(first, &err);
                QVERIFY2(kb, qPrintable(err));
                QCOMPARE(deck::showSettingsOf(*kb), deck::showSettingsOf(*k));
            }
        // A deck with none of these has none of the names in its file.
        auto plain = deck::newPresentation();
        deck::ShowSettings loopOnly;
        loopOnly.loop = true;
        deck::setShowSettings(*plain, loopOnly);
        QVERIFY2(deck::saveAnyPresentationFile(*plain, first, &err), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(fileBytes(first), zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QVERIFY(!content.contains(QStringLiteral("jo:pen-color")) && !content.contains(QStringLiteral("jo:loop")) && !content.contains(QStringLiteral("presentation:show-logo")));
    }

    // A kiosk file that says it is not full screen comes back from our save the same.
    void aKioskInAWindowStaysInAWindowThroughTheAppsSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString page = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\"/>");
        QString err;
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page + QStringLiteral("<presentation:settings presentation:full-screen=\"false\" presentation:endless=\"true\" presentation:pause=\"PT10S\" presentation:transition-on-click=\"disabled\"/>"))), &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(deck::showSettingsOf(*d).kioskWindowed);
        const QString path = dir.filePath(QStringLiteral("k.odp"));
        QVERIFY2(deck::saveAnyPresentationFile(*d, path, &err), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(fileBytes(path), zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QVERIFY(content.contains(QStringLiteral("presentation:full-screen=\"false\"")));
        QVERIFY(content.contains(QStringLiteral("presentation:transition-on-click=\"disabled\"")));
        QVERIFY(deck::showSettingsOf(*deck::importAnyPresentationFile(path, &err)).kioskWindowed);
    }

    // A .pptx save says so, in its list, when the deck holds a show choice only an .odp keeps, and says nothing when it does not (or when the choice is the format's own default).
    void aPptxSaveTellsOfShowChoicesOnlyAnOdpKeeps()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto told = [&](const std::function<void(Document &)> &setup) {
            auto d = deck::newPresentation();
            setup(*d);
            QString err;
            QStringList skipped;
            const bool ok = deck::saveAnyPresentationFile(*d, dir.filePath(QStringLiteral("t.pptx")), &err, &skipped);
            return ok && skipped.join(QLatin1Char('\n')).contains(QStringLiteral("only an OpenDocument presentation keeps"));
        };
        QVERIFY(!told([](Document &) {}));
        QVERIFY(told([](Document &d) { d.appData[QLatin1String(deck::kOdpShowKeptKey)] = QJsonObject{{"mouse-as-pen", true}}; }));
        QVERIFY(told([](Document &d) { d.appData[QLatin1String(deck::kOdpShowKeptKey)] = QJsonObject{{"mouse-visible", false}}; }));
        QVERIFY(!told([](Document &d) { d.appData[QLatin1String(deck::kOdpShowKeptKey)] = QJsonObject{{"mouse-visible", true}, {"show-logo", false}}; }));
        QVERIFY(told([](Document &d) { deck::ShowSettings s; s.type = deck::ShowSettings::Type::Kiosk; s.kioskWindowed = true; deck::setShowSettings(d, s); }));
        QVERIFY(!told([](Document &d) { deck::ShowSettings s; s.type = deck::ShowSettings::Type::Kiosk; s.loop = true; deck::setShowSettings(d, s); }));
    }

    // Hostile values in the settings: colors that are not six hex digits, booleans that are not true or false, and names the show does not know are not taken.
    void showSettingsOfAFileAreTakenOnlyWhenWellFormed()
    {
        const QString page = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\"/>");
        auto open = [&](const QString &attrs) {
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page + QStringLiteral("<presentation:settings xmlns:jo=\"urn:jeffoffice:names:extension:1.0\" ") + attrs + QStringLiteral("/>"))), &err);
            if (!d) qWarning() << err;
            return d;
        };
        auto bad = open(QStringLiteral("jo:pen-color=\"red\" jo:laser-color=\"#12345\" jo:narration=\"yes\" jo:scrollbar=\"0\" presentation:mouse-visible=\"maybe\" presentation:made-up=\"true\" presentation:show-logo=\"%1\""
                                       ).arg(QString(100000, QLatin1Char('9'))));
        QVERIFY(bad);
        QCOMPARE(deck::showSettingsOf(*bad), deck::ShowSettings());
        QVERIFY(!bad->appData.contains(QLatin1String(deck::kOdpShowKeptKey)));
        auto good = open(QStringLiteral("jo:pen-color=\"#0A0b0C\" presentation:mouse-visible=\"false\" presentation:made-up=\"true\""));
        QVERIFY(good);
        QCOMPARE(deck::showSettingsOf(*good).penColor, QColor(0x0a, 0x0b, 0x0c));
        QCOMPARE(good->appData.value(QLatin1String(deck::kOdpShowKeptKey)).toObject(), (QJsonObject{{"mouse-visible", false}}));
    }

    // A reply whose comment was cut at the limit of threads goes with it, and is counted with it.
    void aReplyToACutCommentIsCutAndCounted()
    {
        QString page = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">");
        for (int i = 0; i < comments::kMaxComments + 1; ++i) page += QStringLiteral("<office:annotation svg:x=\"1cm\" svg:y=\"1cm\"><text:p>c%1</text:p></office:annotation>").arg(i);
        for (int r = 0; r < 3; ++r) page += QStringLiteral("<office:annotation xmlns:jo=\"urn:jeffoffice:names:extension:1.0\" jo:reply=\"true\" svg:x=\"1cm\" svg:y=\"1cm\"><text:p>r%1</text:p></office:annotation>").arg(r);
        page += QStringLiteral("</draw:page>");
        QString err;
        QStringList skipped;
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page)), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        const QVector<comments::Comment> list = comments::commentsOf(*d->pages[0]);
        QCOMPARE(int(list.size()), comments::kMaxComments);
        QVERIFY(list.last().replies.isEmpty());   // (it did not take the replies of the one cut)
        QCOMPARE(d->commentsLeftOut, 4);          // the comment and its three replies
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("4 past that")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // A delay that is not a round number of tenths of a second comes back as it was.
    void anEffectsDelayComesBackExactlyInTheOpenFormat()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(20, 20, 60, 40);
        slide.items.push_back(s);
        const int number = deck::shapeNumber(slide, s->id);
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), number));
        for (int delay : {750, 333, 1}) {
            deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), number);
            a.start = deck::EffectStart::AfterPrevious;
            a.delay = delay;
            seq.add(a);
        }
        deck::setAnimations(*d, slide, seq);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const deck::AnimSequence got = deck::readAnimations(*back->pages[0], back.get());
        QCOMPARE(int(got.effects.size()), 4);
        QCOMPARE(got.effects[1].delay, 750);
        QCOMPARE(got.effects[2].delay, 333);
        QCOMPARE(got.effects[3].delay, 1);
    }

    // What an open document file may multiply is held where it is read: counted work, and the rest is said to be left out.
    void odpReadBackIsBounded()
    {
        QString err;
        QStringList skipped;
        // Comments: a thousand of them on a slide, each with a reply, and more replies than a thread may have.
        QString page = QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">");
        for (int i = 0; i < 2600; ++i) {
            page += QStringLiteral("<office:annotation svg:x=\"1cm\" svg:y=\"1cm\"><dc:creator>A%1</dc:creator><text:p>c%1</text:p></office:annotation>").arg(i);
            if (i == 0)
                for (int r = 0; r < 300; ++r) page += QStringLiteral("<office:annotation xmlns:jo=\"urn:jeffoffice:names:extension:1.0\" jo:reply=\"true\" svg:x=\"1cm\" svg:y=\"1cm\"><text:p>r%1</text:p></office:annotation>").arg(r);
        }
        page += QStringLiteral("</draw:page>");
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), page)), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        const QVector<comments::Comment> list = comments::commentsOf(*d->pages[0]);
        QCOMPARE(int(list.size()), comments::kMaxComments);
        QCOMPARE(int(list[0].replies.size()), comments::kMaxReplies);
        QVERIFY(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("comments")));
        // Custom shows: more than a file may list, each naming a slide, and a name with many commas.
        QString shows = QStringLiteral("<presentation:settings presentation:start-page=\"nothing\">");
        for (int i = 0; i < deck::kMaxCustomShows + 50; ++i) shows += QStringLiteral("<presentation:show presentation:name=\"s%1\" presentation:pages=\"p,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,p\"/>").arg(i);
        shows += QStringLiteral("</presentation:settings>");
        skipped.clear();
        d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\"/>") + shows)), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(deck::customShowsOf(*d).size()), deck::kMaxCustomShows);
        QCOMPARE(int(deck::customShowsOf(*d)[0].slides.size()), 2);
        QVERIFY(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("custom shows")));
        QCOMPARE(int(deck::showSettingsOf(*d).slides), int(deck::ShowSettings::Slides::All));
        // Animation: effects past the limit, and nodes nested far past the depth limit.
        auto withEffects = deck::newPresentation();
        Page &slide = *withEffects->pages[0];
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(20, 20, 60, 40);
        slide.items.push_back(shape);
        deck::AnimSequence seq;
        const int number = deck::shapeNumber(slide, shape->id);
        for (int i = 0; i < 40; ++i) seq.add(deck::makeAnim(QStringLiteral("entr.fade"), number));
        deck::setAnimations(*withEffects, slide, seq);
        QCOMPARE(int(deck::readAnimations(slide, withEffects.get()).effects.size()), 40);
        QString deep = QStringLiteral("<anim:par presentation:node-type=\"timing-root\">");
        for (int i = 0; i < 40; ++i) deep += QStringLiteral("<anim:par>");
        deep += QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-appear\"><anim:set smil:targetElement=\"a\" smil:attributeName=\"visibility\" smil:to=\"visible\"/></anim:par>");
        for (int i = 0; i < 40; ++i) deep += QStringLiteral("</anim:par>");
        deep += QStringLiteral("</anim:par>");
        const QString shapeXml = QStringLiteral("<draw:custom-shape draw:id=\"a\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + shapeXml + deep + QStringLiteral("</draw:page>"))), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 0);
        // The same effect, not buried, is read.
        const QString flat = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\"><anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-appear\"><anim:set smil:targetElement=\"a\" smil:attributeName=\"visibility\" smil:to=\"visible\"/></anim:par></anim:par></anim:par></anim:seq></anim:par>");
        d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + shapeXml + flat + QStringLiteral("</draw:page>"))), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(int(deck::readAnimations(*d->pages[0], d.get()).effects.size()), 1);
    }

    // The effects the file holds that have no match here are counted and said to be left out; the others are kept.
    void odpSaysOnlyWhatItLeavesOutOfAnimation()
    {
        QString err;
        QStringList skipped;
        const QString shapeXml = QStringLiteral("<draw:custom-shape draw:id=\"a\" svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"2cm\" svg:height=\"2cm\"><draw:enhanced-geometry draw:type=\"rectangle\"/></draw:custom-shape>");
        const QString known = QStringLiteral("<anim:par presentation:node-type=\"on-click\" presentation:preset-class=\"entrance\" presentation:preset-id=\"ooo-entrance-fade-in\"><anim:transitionFilter smil:dur=\"0.5s\" smil:targetElement=\"a\" smil:type=\"fade\" smil:subtype=\"crossfade\"/></anim:par>");
        const QString unknown = QStringLiteral("<anim:par presentation:node-type=\"with-previous\" presentation:preset-class=\"custom\"><anim:set smil:targetElement=\"a\" smil:attributeName=\"visibility\" smil:to=\"visible\"/></anim:par>");
        const QString clicked = QStringLiteral("<anim:seq presentation:node-type=\"interactive-sequence\"><anim:par smil:begin=\"a.click+0s\">") + known + QStringLiteral("</anim:par></anim:seq>");
        const QString body = QStringLiteral("<anim:par presentation:node-type=\"timing-root\"><anim:seq presentation:node-type=\"main-sequence\"><anim:par smil:begin=\"next\"><anim:par smil:begin=\"0s\">") + known + unknown + unknown
                           + QStringLiteral("</anim:par></anim:par></anim:seq>") + clicked + QStringLiteral("</anim:par>");
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + shapeXml + body + QStringLiteral("</draw:page>"))), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        const deck::AnimSequence seq = deck::readAnimations(*d->pages[0], d.get());
        QCOMPARE(int(seq.effects.size()), 1);
        QCOMPARE(seq.effects[0].kind, QStringLiteral("entr.fade"));
        QCOMPARE(seq.effects[0].duration, 500);
        // (the effect that waits for a click on the object is read, so only the two unknown ones are left out)
        QCOMPARE(seq.triggerEffects(), 1);
        QCOMPARE(int(skipped.size()), 1);
        QVERIFY2(skipped[0].startsWith(QStringLiteral("2 animation")), qPrintable(skipped[0]));
    }

    // Effects that start when an object is clicked are written as the other suite writes them, a sequence of its own aimed at the object, with the same effects as the main sequence's.
    void odpWritesEffectsThatWaitForAClickOnAnObject()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        auto shape = [&](double x) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(x, 400, 60, 40);
            s->fill = Fill::solid(ColorRef::rgb(Qt::red));
            slide.items.push_back(s);
            return deck::shapeNumber(slide, s->id);
        };
        const int a = shape(20), b = shape(100);
        slide.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), {{a, animFadeIn(b, 500)}});
        QCOMPARE(int(deck::timelineOf(slide).triggers.size()), 1);
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        const qsizetype at = content.indexOf(QStringLiteral("presentation:node-type=\"interactive-sequence\""));
        QVERIFY(at >= 0);
        QVERIFY(content.indexOf(QStringLiteral(".click+0s\""), at) > at);
        QVERIFY(content.indexOf(QStringLiteral("presentation:preset-class=\"entrance\""), at) > at);
        QCOMPARE(int(content.count(QStringLiteral("interactive-sequence"))), 1);
        // One whose object is not on the slide is left out, and the person is told.
        slide.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), {{a, animFadeIn(b, 500)}, {77, animFadeIn(b, 500)}});
        skipped.clear();
        const QByteArray again = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY(!again.isEmpty());
        QCOMPARE(int(skipped.size()), 1);
        QVERIFY2(skipped[0].contains(QStringLiteral("clicked")), qPrintable(skipped[0]));
    }

    // Comments are written as the other suite writes them (a note of the page for each, with its author, initials, date, and text; a reply
    // another note), the date and footer of a slide as the page's settings and the declarations, and how the show plays with the custom shows.
    void odpWritesCommentsFootersAndTheShow()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("obj")));
        comments::CommentAuthor pat{QStringLiteral("Pat Doe"), QStringLiteral("PD")}, lee{QStringLiteral("Sam Lee"), QStringLiteral("SL")};
        const QDateTime noon(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::utc());
        const QString first = comments::addComment(*d->pages[1], pat, QStringLiteral("Check\nthe numbers & <more>"), QPointF(100, 40), noon);
        comments::addReply(*d->pages[1], first, lee, QStringLiteral("Done"), noon.addSecs(3600));
        comments::addComment(*d->pages[1], lee, QStringLiteral("Second"), QPointF(300, 200), noon.addDays(1));
        // The footer: a date, the number, and a text.
        deck::FooterOptions footers;
        footers.date = footers.slideNumber = footers.footer = true;
        footers.footerText = QStringLiteral("Confidential <draft>");
        deck::applyFooters(*d, footers);
        // How the show plays, and a custom show of two slides.
        deck::ShowSettings settings;
        settings.type = deck::ShowSettings::Type::Individual;
        settings.loop = true;
        settings.animation = false;
        settings.useTimings = false;
        QVector<deck::CustomShow> shows;
        shows.append({0, QStringLiteral("Short <one>"), {d->pages[2]->id, d->pages[0]->id}});
        deck::setCustomShows(*d, shows);
        settings.slides = deck::ShowSettings::Slides::Custom;
        settings.customShow = 0;
        deck::setShowSettings(*d, settings);
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QDomDocument dom;
        QVERIFY(office::parseXml(zip.value(QStringLiteral("content.xml")), &dom, &err));
        // The comments, in the second page, after its notes.
        const QList<QDomElement> drawPages = odptest::byName(dom, "draw:page");
        const QDomElement page = drawPages.value(1);
        const QList<QDomElement> notes = odptest::byName(page, "officeooo:annotation");
        QCOMPARE(int(notes.size()), 3);
        QCOMPARE(odptest::byName(notes[0], "dc:creator").value(0).text(), QStringLiteral("Pat Doe"));
        QCOMPARE(odptest::byName(notes[0], "meta:creator-initials").value(0).text(), QStringLiteral("PD"));
        QCOMPARE(odptest::byName(notes[0], "dc:date").value(0).text(), QStringLiteral("2026-10-01T12:00:00"));
        const QList<QDomElement> lines = odptest::byName(notes[0], "text:p");
        QCOMPARE(int(lines.size()), 2);
        QCOMPARE(lines[1].text(), QStringLiteral("the numbers & <more>"));
        QCOMPARE(odptest::byName(notes[1], "dc:creator").value(0).text(), QStringLiteral("Sam Lee"));
        QCOMPARE(int(odptest::byName(drawPages[0], "officeooo:annotation").size()), 0);
        // The footer, the number, and the date: the page's settings, the footer text declared once.
        QCOMPARE(content.count(QStringLiteral("<presentation:footer-decl")), 1);
        QVERIFY(content.contains(QStringLiteral(">Confidential &lt;draft&gt;</presentation:footer-decl>")));
        QCOMPARE(content.count(QStringLiteral("presentation:use-footer-name=\"ftr1\"")), 3);
        // All three slides take the one page style that says so.
        QString style = odptest::attrOf(drawPages[0], "draw:style-name");
        QVERIFY(content.contains(QStringLiteral("presentation:display-footer=\"true\" presentation:display-page-number=\"true\" presentation:display-date-time=\"true\"")));
        QCOMPARE(odptest::attrOf(drawPages[1], "draw:style-name"), style);
        QCOMPARE(odptest::attrOf(drawPages[2], "draw:style-name"), style);
        QVERIFY(content.contains(QStringLiteral("<presentation:date-time-decl presentation:name=\"dtd1\" presentation:source=\"current-date\"")));
        // How the show plays.
        const QList<QDomElement> settingsList = odptest::byName(dom, "presentation:settings");
        QCOMPARE(int(settingsList.size()), 1);
        const QDomElement st = settingsList[0];
        auto presentationAttr = [&](const char *name) { return odptest::attrOf(st, (QByteArray("presentation:") + name).constData()); };
        QCOMPARE(presentationAttr("full-screen"), QStringLiteral("false"));
        QCOMPARE(presentationAttr("endless"), QStringLiteral("true"));
        QCOMPARE(presentationAttr("animations"), QStringLiteral("disabled"));
        QCOMPARE(presentationAttr("force-manual"), QStringLiteral("true"));
        QCOMPARE(presentationAttr("show"), QStringLiteral("Short <one>"));
        const QList<QDomElement> shownPages = odptest::byName(st, "presentation:show");
        QCOMPARE(int(shownPages.size()), 1);
        const QStringList names = odptest::attrOf(shownPages[0], "presentation:pages").split(QLatin1Char(','));
        QCOMPARE(int(names.size()), 2);
        // The names it lists are those of the slides it plays, the third and then the first.
        auto pageName = [&](int i) { return odptest::attrOf(drawPages[i], "draw:name"); };
        QCOMPARE(names[0], pageName(2));
        QCOMPARE(names[1], pageName(0));
        // Read back, the footer is on the slides again and the notes are left to the standard.
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 3);
        for (const auto &readPage : back->pages) {
            QSet<QString> kinds;
            for (const ItemPtr &it : readPage->items) {
                kinds.insert(deck::placeholderType(*it));
                if (deck::placeholderType(*it) == QLatin1String("ftr")) QCOMPARE(textOf(*back, *it), QStringLiteral("Confidential <draft>"));
            }
            QVERIFY(kinds.contains(QStringLiteral("ftr")) && kinds.contains(QStringLiteral("sldNum")) && kinds.contains(QStringLiteral("dt")));
        }
    }

    // What an .odp has no form for is said when the presentation is written: the sections, an inner shadow, and a reflection.
    void odpSaysWhatItLeavesOut()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        deck::addSection(*d, 0, QStringLiteral("Opening"));
        deck::addSection(*d, 1, QStringLiteral("Middle"));
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(20, 20, 60, 40);
        s->fill = Fill::solid(ColorRef::rgb(Qt::red));
        s->fx.shadow.on = true;
        s->fx.shadow.inner = true;
        s->fx.reflection.on = true;
        d->pages[1]->items.push_back(s);
        QString err;
        QStringList skipped;
        QVERIFY(!deck::exportOdp(*d, false, &err, &skipped).isEmpty());
        const QString all = skipped.join(QLatin1Char('\n'));
        QVERIFY2(all.contains(QStringLiteral("Sections")), qPrintable(all));
        QVERIFY2(all.contains(QStringLiteral("Inner shadows")), qPrintable(all));
        QVERIFY2(!all.contains(QStringLiteral("Reflections")), qPrintable(all));   // a reflection is kept (in an attribute of ours)
        // A presentation with nothing of that kind says nothing.
        skipped.clear();
        QVERIFY(!deck::exportOdp(*deck::newPresentation(), false, &err, &skipped).isEmpty());
        QVERIFY(skipped.isEmpty());
    }

    // A movie or sound is written the way the other suite writes one: a frame whose plug-in plays the file (kept in the package under
    // Media/, with its type in the manifest) and whose picture is the poster; read back, the poster is still there.
    void odpWritesMoviesAndSoundsAsPlugIns()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        QImage poster(320, 180, QImage::Format_RGB32);
        poster.fill(QColor(30, 90, 160));
        const QByteArray movie(2000, 'v'), sound(900, 's');
        auto video = deck::newMediaPicture(*d, slide, movie, QStringLiteral("Clip.mp4"), poster, 12345);
        QVERIFY(video);
        slide.items.push_back(video);
        auto audio = deck::newMediaPicture(*d, slide, sound, QStringLiteral("Tune.wav"), QImage(), 5000);
        QVERIFY(audio);
        slide.items.push_back(audio);
        QVERIFY(video->sourceId != audio->sourceId);
        // The movie plays when it is clicked on, the sound with the slide's clicks.
        deck::MediaPlay onClick;
        onClick.start = deck::MediaStart::WhenClickedOn;
        deck::setMediaPlay(slide, *video, onClick, 12345);
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('\n'))));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        QCOMPARE(zip.value(QStringLiteral("Media/media1.mp4")), movie);
        QCOMPARE(zip.value(QStringLiteral("Media/media2.wav")), sound);
        const QString manifest = QString::fromUtf8(zip.value(QStringLiteral("META-INF/manifest.xml")));
        QVERIFY(manifest.contains(QStringLiteral("manifest:full-path=\"Media/media1.mp4\" manifest:media-type=\"video/mp4\"")));
        QVERIFY(manifest.contains(QStringLiteral("manifest:full-path=\"Media/media2.wav\" manifest:media-type=\"audio/wav\"")));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QVERIFY(content.contains(QStringLiteral("<draw:plugin xlink:href=\"Media/media1.mp4\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\" draw:mime-type=\"video/mp4\">")));
        QVERIFY(content.contains(QStringLiteral("<draw:param draw:name=\"Loop\" draw:value=\"false\"/>")));
        QVERIFY(content.contains(QStringLiteral("draw:mime-type=\"audio/wav\"")));
        // What starts them is written as the other suite writes it: the call to play, and a click on a movie that pauses it.
        QVERIFY(content.contains(QStringLiteral("presentation:preset-class=\"media-call\"")));
        QVERIFY(content.contains(QStringLiteral("anim:command=\"play\"")));
        QVERIFY(content.contains(QStringLiteral("presentation:node-type=\"interactive-sequence\"")));
        QVERIFY(content.contains(QStringLiteral("anim:command=\"toggle-pause\"")));
        QVERIFY(content.contains(QStringLiteral(".click+0s\"")));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        int pictures = 0;
        for (const ItemPtr &it : back->pages[0]->items) pictures += it->type() == ItemType::Picture;
        QCOMPARE(pictures, 2);
    }

    // A bullet in front of nothing is drawn by the other suite, and not here: an empty paragraph in a list is written outside the list, so it
    // has no bullet there either, and the numbers of a numbered list go on after it.
    void odpWritesEmptyListParagraphsOutsideTheList()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(20, 20, 300, 200);
        t->storyId = d->createStory();
        QTextDocument *sd = d->storyDoc(t->storyId);
        QTextCursor c(sd);
        QTextBlockFormat level0;
        level0.setLeftMargin(27);
        level0.setTextIndent(-27);
        level0.setProperty(tp::ListLevel, 0);
        QTextListFormat numbers;
        numbers.setStyle(QTextListFormat::ListDecimal);
        c.setBlockFormat(level0);
        c.createList(numbers);
        c.insertBlock();   // the first paragraph stays empty
        c.insertText(QStringLiteral("One"));
        c.insertBlock();
        c.insertBlock();   // an empty one in the middle
        c.insertText(QStringLiteral("Two"));
        d->pages[1]->items.push_back(t);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        const int at = content.indexOf(QStringLiteral("<draw:text-box"));
        const QString box = content.mid(at, content.indexOf(QStringLiteral("</draw:text-box>"), at) - at);
        QCOMPARE(box.count(QStringLiteral("<text:list-item>")), 2);
        QCOMPARE(box.count(QRegularExpression(QStringLiteral("<text:p text:style-name=\"[^\"]*\"/>"))), 2);
        // The empty paragraph in front of the first is not in a list; the second list carries on the numbers.
        QVERIFY(box.indexOf(QStringLiteral("<text:p ")) < box.indexOf(QStringLiteral("<text:list ")));
        QVERIFY(box.contains(QStringLiteral("text:continue-numbering=\"true\"")));
    }

    // A tab at the start of a paragraph that hangs (its first line stands out to the left of the rest) goes to where the rest begin. The
    // other suite puts it a whole step on, so the first line is written to begin there without the tab; drawn again, it is the same.
    void odpWritesAHangingParagraphThatStartsWithATabWithoutTheTab()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(20, 20, 300, 200);
        t->storyId = d->createStory();
        QTextDocument *sd = d->storyDoc(t->storyId);
        QTextCursor c(sd);
        QTextBlockFormat hanging;
        hanging.setLeftMargin(27);
        hanging.setTextIndent(-27);
        c.setBlockFormat(hanging);
        c.insertText(QStringLiteral("\t(1) Hangs from the tab, and wraps onto a second line that starts at the indent"));
        c.insertBlock(hanging);
        c.insertText(QStringLiteral("\t\tTwo tabs stay as they are"));
        c.insertBlock(hanging);
        c.insertText(QStringLiteral("(3) No tab here, so it hangs"));
        d->pages[1]->items.push_back(t);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        // Only the paragraph with two tabs keeps any: its two.
        QCOMPARE(content.count(QStringLiteral("<text:tab/>")), 2);
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        LayoutCache cacheA, cacheB;
        PaintContext ca, cb;
        ca.doc = d.get();
        ca.cache = &cacheA;
        ca.opt.output = true;
        cb.doc = back.get();
        cb.cache = &cacheB;
        cb.opt.output = true;
        const QImage ia = Renderer::renderToImage(ca, 1, 1.0).convertToFormat(QImage::Format_Grayscale8), ib = Renderer::renderToImage(cb, 1, 1.0).convertToFormat(QImage::Format_Grayscale8);
        QCOMPARE(ia.size(), ib.size());
        qint64 total = 0;
        for (int y = 0; y < ia.height(); ++y)
            for (int x = 0; x < ia.width(); ++x) total += std::abs(int(ia.constScanLine(y)[x]) - int(ib.constScanLine(y)[x]));
        QVERIFY2(double(total) / (ia.width() * ia.height()) < 0.5, qPrintable(QString::number(double(total) / (ia.width() * ia.height()))));
    }

    // How far a tab goes where the paragraph has no stops is the presentation's own (a presentation made elsewhere often says an inch, not
    // half of one): it is written with each paragraph, and read back, a tab at the start of a line goes as far.
    void odpKeepsHowFarATabGoes()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        d->defaultTabStop = 72;
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(20, 20, 400, 100);
        t->storyId = d->createStory(QStringLiteral("\tTabbed in a whole inch, and then some more words to wrap onto a second line"));
        d->pages[1]->items.push_back(t);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        QVERIFY(QString::fromUtf8(zip.value(QStringLiteral("content.xml"))).contains(QStringLiteral("loext:tab-stop-distance=\"2.54cm\"")));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        LayoutCache cacheA, cacheB;
        PaintContext ca, cb;
        ca.doc = d.get();
        ca.cache = &cacheA;
        ca.opt.output = true;
        cb.doc = back.get();
        cb.cache = &cacheB;
        cb.opt.output = true;
        const QImage ia = Renderer::renderToImage(ca, 1, 1.0).convertToFormat(QImage::Format_Grayscale8), ib = Renderer::renderToImage(cb, 1, 1.0).convertToFormat(QImage::Format_Grayscale8);
        QCOMPARE(ia.size(), ib.size());
        qint64 total = 0;
        for (int y = 0; y < ia.height(); ++y)
            for (int x = 0; x < ia.width(); ++x) total += std::abs(int(ia.constScanLine(y)[x]) - int(ib.constScanLine(y)[x]));
        QVERIFY2(double(total) / (ia.width() * ia.height()) < 0.5, qPrintable(QString::number(double(total) / (ia.width() * ia.height()))));
    }

    // A bullet of a paragraph whose first line is set in from the rest (a positive first line indent) stands where that line starts: the
    // list's level says so, with no width for the label to hang in.
    void odpPutsABulletWhereAnIndentedFirstLineStarts()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(20, 20, 300, 100);
        t->storyId = d->createStory();
        QTextDocument *sd = d->storyDoc(t->storyId);
        QTextCursor c(sd);
        QTextBlockFormat bf;
        bf.setLeftMargin(10);
        bf.setTextIndent(20);
        bf.setProperty(tp::ListLevel, 0);
        QTextListFormat bullets;
        bullets.setStyle(QTextListFormat::ListDisc);
        bullets.setProperty(tp::BulletChar, QStringLiteral("•"));
        c.setBlockFormat(bf);
        c.createList(bullets);
        c.insertText(QStringLiteral("Set in"));
        d->pages[1]->items.push_back(t);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        // 10 + 20 points in from the left, 1.0583 cm.
        QVERIFY2(content.contains(QStringLiteral("text:space-before=\"1.0583cm\" text:min-label-width=\"0cm\"")), qPrintable(content.mid(content.indexOf(QStringLiteral("text:list-level-style-bullet")), 400)));
    }

    // The other suite mirrors a picture side to side only (a mirror from top to bottom is ignored): a picture turned over is written as turned
    // half a turn and mirrored side to side, which is the same picture.
    void odpWritesAPictureTurnedOverAsAHalfTurnAndAMirror()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        // Red at the top left, blue below, green on the right: no way to mistake one flip for another.
        QImage image(60, 40, QImage::Format_RGB32);
        image.fill(Qt::green);
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 30; ++x) image.setPixelColor(x, y, y < 20 ? QColor(Qt::red) : QColor(Qt::blue));
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        auto make = [&](bool flipH, bool flipV, double turn, const QRectF &where) {
            auto pic = std::make_shared<PictureItem>();
            pic->imageId = d->addImage(png, QStringLiteral("png"));
            pic->rect = where;
            pic->imgRect = QRectF(QPointF(0, 0), where.size());
            pic->flipH = flipH;
            pic->flipV = flipV;
            pic->rotation = turn;
            d->pages[1]->items.push_back(pic);
        };
        make(false, true, 0, QRectF(20, 20, 120, 80));
        make(true, true, 0, QRectF(160, 20, 120, 80));
        make(false, true, 180, QRectF(300, 20, 120, 80));
        make(true, false, 30, QRectF(20, 140, 120, 80));
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QVERIFY(!content.contains(QStringLiteral("style:mirror=\"vertical")));
        QVERIFY(!content.contains(QStringLiteral("horizontal vertical")));
        QVERIFY(content.contains(QStringLiteral("style:mirror=\"horizontal\"")));
        // Read back, and drawn, the slide is the same.
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        LayoutCache cacheA, cacheB;
        PaintContext ca, cb;
        ca.doc = d.get();
        ca.cache = &cacheA;
        ca.opt.output = true;
        cb.doc = back.get();
        cb.cache = &cacheB;
        cb.opt.output = true;
        const QImage ia = Renderer::renderToImage(ca, 1, 1.0).convertToFormat(QImage::Format_RGB32), ib = Renderer::renderToImage(cb, 1, 1.0).convertToFormat(QImage::Format_RGB32);
        QCOMPARE(ia.size(), ib.size());
        // The same drawing twice, so text and edges have the same fringes in both: any pixel that differs at all by more than a rounding is a real difference.
        qint64 differing = 0;
        for (int y = 0; y < ia.height(); ++y)
            for (int x = 0; x < ia.width(); ++x) {
                const QRgb a = ia.pixel(x, y), b = ib.pixel(x, y);
                differing += std::abs(qRed(a) - qRed(b)) > 8 || std::abs(qGreen(a) - qGreen(b)) > 8 || std::abs(qBlue(a) - qBlue(b)) > 8;
            }
        QVERIFY2(differing == 0, qPrintable(QString::number(differing)));
    }

    // A presentation's own parts call a movie "video/unknown", which the other suite doesn't take for a movie it can play: the type written
    // is the one the file's ending gives. A movie that is linked, not kept in the presentation, keeps its address and its picture; one with
    // neither says it was left out.
    void odpWritesMoviesWhateverTheirTypeAndWherever()
    {
        auto d = deck::newPresentation();
        Page &slide = *d->pages[0];
        QImage poster(320, 180, QImage::Format_RGB32);
        poster.fill(QColor(0, 0, 0));
        auto kept = deck::newMediaPicture(*d, slide, QByteArray(1500, 'k'), QStringLiteral("Kept.mp4"), poster, 9000);
        QVERIFY(kept);
        slide.items.push_back(kept);
        d->media[kept->mediaId].contentType = QStringLiteral("video/unknown");
        auto linked = deck::newMediaPicture(*d, slide, QByteArray(10, 'l'), QStringLiteral("Linked.mp4"), poster, 9000);
        QVERIFY(linked);
        slide.items.push_back(linked);
        linked->mediaId.clear();
        linked->mediaLink = QStringLiteral("https://example.com/clip.mp4");
        auto lost = deck::newMediaPicture(*d, slide, QByteArray(10, 'x'), QStringLiteral("Lost.mp4"), poster, 9000);
        QVERIFY(lost);
        slide.items.push_back(lost);
        lost->mediaId.clear();
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QVERIFY2(content.contains(QStringLiteral("xlink:href=\"Media/media1.mp4\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\" draw:mime-type=\"video/mp4\"")), qPrintable(content.left(3000)));
        QVERIFY(QString::fromUtf8(zip.value(QStringLiteral("META-INF/manifest.xml"))).contains(QStringLiteral("manifest:full-path=\"Media/media1.mp4\" manifest:media-type=\"video/mp4\"")));
        QVERIFY(content.contains(QStringLiteral("<draw:plugin xlink:href=\"https://example.com/clip.mp4\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\" draw:mime-type=\"application/vnd.sun.star.media\">")));
        // All three keep their picture.
        QCOMPARE(content.count(QStringLiteral("<draw:image ")), 3);
        QCOMPARE(content.count(QStringLiteral("<draw:plugin ")), 2);
        QCOMPARE(int(skipped.size()), 1);
        QVERIFY2(skipped[0].contains(QStringLiteral("movie or sound")), qPrintable(skipped[0]));
    }

    // The other suite reads a link's words as plain text: they are written straight in the link, the span that styles them around it.
    void odpWritesLinkWordsInsideTheLink()
    {
        QString err;
        auto d = deck::importOdp(odptest::sampleOdp(), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        QVERIFY(content.contains(QStringLiteral("<text:a xlink:type=\"simple\" xlink:href=\"https://example.com/a?b=1&amp;c=2\">the site</text:a>")));
        QVERIFY(!content.contains(QStringLiteral("xlink:type=\"simple\" xlink:href=\"https://example.com/a?b=1&amp;c=2\"><text:span")));
    }

    // Text the presentation program shrank to fit (a:normAutofit's fontScale and lnSpcReduction) can't keep that scale in this kind of file:
    // it is written at the size it was shrunk to, with the margins and the line spacing so, and read back it looks as it did.
    void odpWritesShrunkTextAtTheSizeItWasShrunkTo()
    {
        Parts p = samplePptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        QString lines;
        for (int i = 0; i < 12; ++i) lines += para(QStringLiteral("Line %1 of a long list").arg(i + 1));
        xml.replace(QStringLiteral("</p:spTree>"), QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"30\" name=\"Shrunk\"/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr><p:spPr>")
                                                       + xfrm(0, 0, 4572000, 2540000)
                                                       + QStringLiteral("</p:spPr><p:txBody><a:bodyPr><a:normAutofit fontScale=\"62500\" lnSpcReduction=\"20000\"/></a:bodyPr><a:lstStyle/>")
                                                       + lines + QStringLiteral("</p:txBody></p:sp></p:spTree>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        auto find = [](const Document &doc, const QString &name) -> TextItem * {
            for (const auto &it : doc.pages[0]->items)
                if (it->name == name && it->type() == ItemType::Text) return static_cast<TextItem *>(it.get());
            return nullptr;
        };
        TextItem *t = find(*d, QStringLiteral("Shrunk"));
        QVERIFY(t && t->fitAsStored);
        LayoutCache cacheA, cacheB;
        const auto original = cacheA.textFrame(*d, *t, 1, RenderOptions());
        const auto before = original.layout->lineInfo(0);
        QCOMPARE(int(before.size()), 12);
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        // 18 points at 62.5% is 11.25, drawn in whole points as the program draws it (the lines 20 points closer is a share of 80% of the 100%).
        QVERIFY2(content.contains(QStringLiteral("fo:font-size=\"11pt\"")), qPrintable(content.left(3000)));
        QVERIFY(content.contains(QStringLiteral("fo:line-height=\"80%\"")));
        const int shrinking = content.count(QStringLiteral("style:shrink-to-fit=\"true\""));
        QVERIFY(shrinking >= 1);
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        TextItem *again = find(*back, QStringLiteral("Shrunk"));
        QVERIFY(again);
        const auto reread = cacheB.textFrame(*back, *again, 1, RenderOptions());
        const auto after = reread.layout->lineInfo(0);
        QCOMPARE(int(after.size()), 12);
        QVERIFY2(std::abs(after[1].baseline - after[0].baseline - (before[1].baseline - before[0].baseline)) < 0.1,
                 qPrintable(QStringLiteral("%1 vs %2").arg(after[1].baseline - after[0].baseline).arg(before[1].baseline - before[0].baseline)));
        // In a box too short for it at that size (as a design's sample text often is), the program left it as it was and shows it so: it isn't
        // set to shrink here, or the other suite would shrink it the moment the file is opened.
        t->rect.setHeight(60);
        const QByteArray shortBox = deck::exportOdp(*d, false, &err);
        QVERIFY2(!shortBox.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip2;
        QVERIFY(readZip(shortBox, zip2, &err));
        QCOMPARE(QString::fromUtf8(zip2.value(QStringLiteral("content.xml"))).count(QStringLiteral("style:shrink-to-fit=\"true\"")), shrinking - 1);
    }

    // A shape whose text shrinks to fit keeps that too: the text is written at the size it was shrunk to, with the shrink set, and read back
    // it is drawn as it was.
    void odpKeepsAShapesShrinkToFit()
    {
        auto d = deck::newPresentation();
        auto s = std::make_shared<ShapeItem>();
        s->name = QStringLiteral("Shrunk");
        s->shape = QStringLiteral("roundRect");
        s->rect = QRectF(100, 100, 150, 60);
        s->storyId = d->createStory();
        QTextDocument *story = d->storyDoc(s->storyId);
        story->setPlainText(QStringLiteral("alpha beta gamma delta epsilon zeta eta theta"));
        QTextCursor c(story);
        c.select(QTextCursor::Document);
        QTextCharFormat f;
        f.setFontPointSize(24);
        c.mergeCharFormat(f);
        s->shrinks = true;
        s->fitScale = 0.625;
        s->fitLineCut = 10;
        d->pages[0]->items.push_back(s);
        LayoutCache cacheA, cacheB;
        PaintContext ctxA;
        ctxA.doc = d.get();
        ctxA.cache = &cacheA;
        QPointF origin;
        const auto before = Renderer::shapeTextLayout(ctxA, *s, &origin)->lineInfo(0);
        QVERIFY(!before.isEmpty());
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const ShapeItem *again = nullptr;
        for (const auto &it : back->pages[0]->items)
            if (it->name == QStringLiteral("Shrunk") && it->type() == ItemType::Shape) again = static_cast<const ShapeItem *>(it.get());
        QVERIFY(again);
        QVERIFY(again->shrinks);
        PaintContext ctxB;
        ctxB.doc = back.get();
        ctxB.cache = &cacheB;
        const auto after = Renderer::shapeTextLayout(ctxB, *again, &origin)->lineInfo(0);
        QCOMPARE(after.size(), before.size());
        QVERIFY2(qAbs(after[0].pointSize - before[0].pointSize) < 0.01, qPrintable(QStringLiteral("%1 vs %2").arg(after[0].pointSize).arg(before[0].pointSize)));
        QVERIFY2(std::abs(after[1].baseline - after[0].baseline - (before[1].baseline - before[0].baseline)) < 0.1,
                 qPrintable(QStringLiteral("%1 vs %2").arg(after[1].baseline - after[0].baseline).arg(before[1].baseline - before[0].baseline)));
    }

    // The space around shrunk paragraphs goes into the other kind of file as it is drawn here: the points as written, the share of a line
    // at the size the text was shrunk to; read back, the lines are where they were.
    void odpWritesShrunkTextsSpaceAsItIsDrawn()
    {
        Parts p = samplePptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        QString paras;
        for (int i = 0; i < 5; ++i)
            paras += QStringLiteral("<a:p><a:pPr marL=\"228600\" indent=\"-228600\"><a:lnSpc><a:spcPct val=\"90000\"/></a:lnSpc><a:spcBef><a:spcPct val=\"20000\"/></a:spcBef><a:spcAft><a:spcPts val=\"600\"/></a:spcAft>"
                                    "<a:buFont typeface=\"Arial\"/><a:buChar char=\"&#8226;\"/></a:pPr><a:r><a:rPr lang=\"en-US\" sz=\"2800\"/><a:t>Paragraph %1</a:t></a:r></a:p>").arg(i + 1);
        xml.replace(QStringLiteral("</p:spTree>"), QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"30\" name=\"Shrunk\"/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr><p:spPr>")
                                                       + xfrm(0, 0, 4572000, 3200000)
                                                       + QStringLiteral("</p:spPr><p:txBody><a:bodyPr><a:normAutofit fontScale=\"85000\" lnSpcReduction=\"20000\"/></a:bodyPr><a:lstStyle/>")
                                                       + paras + QStringLiteral("</p:txBody></p:sp></p:spTree>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        auto find = [](const Document &doc) -> TextItem * {
            for (const auto &it : doc.pages[0]->items)
                if (it->name == QLatin1String("Shrunk") && it->type() == ItemType::Text) return static_cast<TextItem *>(it.get());
            return nullptr;
        };
        TextItem *t = find(*d);
        QVERIFY(t && t->fitAsStored);
        LayoutCache cacheA, cacheB;
        const auto before = cacheA.textFrame(*d, *t, 1, RenderOptions()).layout->lineInfo(0);
        QCOMPARE(int(before.size()), 5);
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        TextItem *again = find(*back);
        QVERIFY(again);
        const auto after = cacheB.textFrame(*back, *again, 1, RenderOptions()).layout->lineInfo(0);
        QCOMPARE(int(after.size()), 5);
        QVERIFY2(std::abs(after[0].pointSize - 24) < 0.01, qPrintable(QString::number(after[0].pointSize)));
        for (int i = 1; i < 5; ++i)
            QVERIFY2(std::abs((after[i].baseline - after[0].baseline) - (before[i].baseline - before[0].baseline)) < 0.1,
                     qPrintable(QStringLiteral("%1: %2 vs %3").arg(i).arg(after[i].baseline - after[0].baseline).arg(before[i].baseline - before[0].baseline)));
    }

    // A run is kerned in the other kind of file by the size it is drawn at, as it is laid out here (the program: a 37 point run kerned from 14
    // is kerned at 20 points and not at 11 when shrunk), not by the size it was written at.
    void odpKernsShrunkTextByTheSizeItIsDrawnAt()
    {
        Parts p = samplePptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        QString boxes;
        int id = 30;
        for (const char *scale : {"30000", "55000"}) {
            boxes += QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"Box%1\"/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr><p:spPr>").arg(id) + xfrm(0, (id - 30) * 1500000, 4572000, 1000000)
                     + QStringLiteral("</p:spPr><p:txBody><a:bodyPr><a:normAutofit fontScale=\"%1\"/></a:bodyPr><a:lstStyle/>").arg(QLatin1String(scale))
                     + QStringLiteral("<a:p><a:r><a:rPr lang=\"en-US\" sz=\"3700\" kern=\"1400\"/><a:t>AVAVAV</a:t></a:r></a:p></p:txBody></p:sp>");
            ++id;
        }
        xml.replace(QStringLiteral("</p:spTree>"), boxes + QStringLiteral("</p:spTree>"));
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        QString err;
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        // 37 points at 30 percent are 11 (below 14: not kerned); at 55 percent are 20 (kerned).
        QRegularExpression styleRe(QStringLiteral("<style:text-properties[^>]*fo:font-size=\"(\\d+)pt\"[^>]*>"));
        int small = 0, large = 0;
        for (auto it = styleRe.globalMatch(content); it.hasNext();) {
            const auto m = it.next();
            if (m.captured(1) == QLatin1String("11")) {
                ++small;
                QVERIFY2(m.captured(0).contains(QStringLiteral("style:letter-kerning=\"false\"")), qPrintable(m.captured(0)));
            } else if (m.captured(1) == QLatin1String("20")) {
                ++large;
                QVERIFY2(m.captured(0).contains(QStringLiteral("style:letter-kerning=\"true\"")), qPrintable(m.captured(0)));
            }
        }
        QVERIFY(small >= 1 && large >= 1);
    }

    // A gradient whose first color doesn't start at its beginning (the ends are padded with the colors) and one that fades in the middle keep
    // their stops: written with stops of their own, as the other suite writes them, beside the two ends a program without stops reads.
    void odpWritesGradientsWithStopsOfTheirOwn()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        auto make = [&](const QVector<GradientStop> &stops) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(20, 20, 200, 100);
            s->fill.type = Fill::Gradient;
            s->fill.stops = stops;
            s->fill.color = stops.first().color;
            s->fill.color2 = stops.last().color;
            s->fill.angle = 90;
            d->pages[1]->items.push_back(s);
        };
        make({{0.1, ColorRef::rgb(Qt::red), 0}, {1.0, ColorRef::rgb(Qt::blue), 0}});
        make({{0.0, ColorRef::rgb(Qt::red), 0}, {0.5, ColorRef::rgb(Qt::green), 0.8}, {1.0, ColorRef::rgb(Qt::blue), 0}});
        make({{0.0, ColorRef::rgb(Qt::red), 0}, {1.0, ColorRef::rgb(Qt::blue), 0}});
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml"))) + QString::fromUtf8(zip.value(QStringLiteral("styles.xml")));
        // The padded one has two stops, the fading one three, and the plain one none.
        QCOMPARE(content.count(QStringLiteral("<loext:gradient-stop svg:offset=\"0.1\"")), 1);
        QCOMPARE(content.count(QStringLiteral("<loext:gradient-stop")), 5);
        QCOMPARE(content.count(QStringLiteral("<loext:opacity-stop")), 3);
        QVERIFY(content.contains(QStringLiteral("<loext:opacity-stop svg:offset=\"0.5\" svg:stop-opacity=\"0.2\"/>")));
    }

    // Pairs of letters are kerned from the size the text says (14 points when it says none), as the text is set here, so another program sets the
    // lines the same way.
    void odpSaysWhichTextIsKerned()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(20, 20, 300, 100);
        t->storyId = d->createStory();
        QTextDocument *sd = d->storyDoc(t->storyId);
        QTextCursor c(sd);
        QTextCharFormat big, small, early;
        big.setFontPointSize(20);
        small.setFontPointSize(10);
        early.setFontPointSize(12);
        early.setProperty(tp::KernAbove, 12.0);
        c.insertText(QStringLiteral("Big"), big);
        c.insertText(QStringLiteral("Small"), small);
        c.insertText(QStringLiteral("Early"), early);
        d->pages[1]->items.push_back(t);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        auto kerned = [&](const char *size) {
            const int at = content.indexOf(QStringLiteral("fo:font-size=\"%1pt\"").arg(QLatin1String(size)));
            return at < 0 ? QString() : content.mid(at, 1500).section(QStringLiteral("style:letter-kerning=\""), 1).section(QLatin1Char('"'), 0, 0);
        };
        QCOMPARE(kerned("20"), QStringLiteral("true"));
        QCOMPARE(kerned("10"), QStringLiteral("false"));
        QCOMPARE(kerned("12"), QStringLiteral("true"));
    }

    // A shadow on words is kept in an .odp (its offset, for other programs); the effects that kind of file has no form for on words (a glow, a
    // reflection, an inner shadow) are kept in an attribute of ours, so they come back (and nothing is listed as lost).
    void odpKeepsAShadowOnWordsAndTheRestInOurAttribute()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        auto t = std::make_shared<TextItem>();
        t->name = QStringLiteral("Effects");
        t->rect = QRectF(20, 20, 300, 100);
        t->storyId = d->createStory();
        QTextCursor c(d->storyDoc(t->storyId));
        QTextCharFormat shaded, glowing;
        shaded.setFontPointSize(20);
        shaded.setProperty(tp::TextFx, shadowOf(QColor(0, 0, 0), 3, 4, 90).toJson());
        TextEffects rest;
        rest.glow.on = true;
        rest.glow.radius = 6;
        rest.reflection.on = true;
        rest.inner.on = true;
        glowing.setFontPointSize(20);
        glowing.setProperty(tp::TextFx, rest.toJson());
        c.insertText(QStringLiteral("Shaded"), shaded);
        c.insertText(QStringLiteral("Other"), glowing);
        d->pages[1]->items.push_back(t);
        QString err;
        QStringList skipped;
        const QByteArray bytes = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        // 4 points down: no distance across, 4 along.
        QVERIFY2(content.contains(QStringLiteral("fo:text-shadow=\"0.00pt 4.00pt\"")), qPrintable(content.left(3000)));
        QVERIFY(content.contains(QStringLiteral("jo:text-effects=")));
        const QString notes = skipped.join(QLatin1Char('\n'));
        QVERIFY2(!notes.contains(QStringLiteral("Reflections")) && !notes.contains(QStringLiteral("Inner shadows")) && !notes.contains(QStringLiteral("Glows")), qPrintable(notes));
        // They come back: the shadow by its offset and the rest as they were.
        std::unique_ptr<Document> back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const Item *again = nullptr;
        walkItems(back->pages[1]->items, [&](const ItemPtr &it) {
            if (it->name == QLatin1String("Effects")) again = it.get();
        });
        QVERIFY(again);
        QTextCursor read(back->storyDoc(static_cast<const TextItem *>(again)->storyId));
        read.setPosition(9);
        const TextEffects got = TextEffects::fromJson(read.charFormat().stringProperty(tp::TextFx));
        QVERIFY(got.glow.on && got.reflection.on && got.inner.on);
        QCOMPARE(got.glow.radius, 6.0);
    }

private:
    // The first table of the first slide of an open document presentation, in `d`.
    static const TableItem *odpFirstTable(const Document &d)
    {
        if (d.pages.isEmpty()) return nullptr;
        for (const auto &it : d.pages[0]->items)
            if (it->type() == ItemType::Table) return static_cast<const TableItem *>(it.get());
        return nullptr;
    }
    // A slide with a table: its columns and rows (as the table's XML), in a frame 20 by 10 centimeters.
    static QString odpTablePage(const QString &table)
    {
        return QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\"><draw:frame svg:width=\"20cm\" svg:height=\"10cm\" svg:x=\"1cm\" svg:y=\"1cm\">"
                              "<table:table>%1</table:table></draw:frame></draw:page>").arg(table);
    }

private Q_SLOTS:
    // The rows of a table are fitted to the text in their cells as the file has it: text in the second set of Wingdings, which a slide's reader leaves as it stands, is measured as the
    // letters it is, whether or not the machine has the font (it is not turned into pictures there, which are far wider than these letters and would make the rows taller).
    void odpTableRowsAreFittedToTheTextAsItStandsWhateverTheMachineHas()
    {
        const auto reset = qScopeGuard([] { jp::overrideFamilyForTest(QStringLiteral("Wingdings 2"), -1); });
        const QString styles = odptest::sampleAutomaticStyles() + QStringLiteral("<style:style style:name=\"W2\" style:family=\"paragraph\"><style:text-properties style:font-name=\"Wingdings 2\" fo:font-size=\"12pt\"/></style:style>");
        const QString table = QStringLiteral("<table:table-column table:style-name=\"co1\"/><table:table-row table:style-name=\"ro1\"><table:table-cell><text:p text:style-name=\"W2\">%1</text:p></table:table-cell></table:table-row>")
                                  .arg(QString(80, QLatin1Char('j')));
        auto rowHeight = [&](int installed) {
            jp::overrideFamilyForTest(QStringLiteral("Wingdings 2"), installed);
            QString err;
            auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(styles, odpTablePage(table))), &err);
            const TableItem *t = d ? odpFirstTable(*d) : nullptr;
            return t && !t->rowH.isEmpty() ? t->rowH[0] : -1.0;
        };
        const double missing = rowHeight(0), present = rowHeight(1);
        QVERIFY(present > 0);
        QCOMPARE(missing, present);
    }

    // A table that repeats one cell down and across (a file of 1.6 KB: a hundred rows of a hundred cells of two thousand characters, in cells
    // a fifth of a centimeter wide) is made of one copy of the cell: it took seven minutes, parsing and laying out each of its 10,000
    // cells. Its text is kept to a budget, and the rows are fitted only to as much of it as can be laid out in seconds.
    void odpReadsATableOfRepeatedCellsToABudget()
    {
        const QString word(2000, QLatin1Char('a'));
        const QString table = QStringLiteral("<table:table-column table:number-columns-repeated=\"100\"/><table:table-row table:number-rows-repeated=\"100\">"
                                             "<table:table-cell table:number-columns-repeated=\"100\"><text:p>%1</text:p></table:table-cell></table:table-row>").arg(word);
        QString err;
        QStringList skipped;
        std::unique_ptr<Document> d;
        const deck::OdpImportWork before = deck::odpImportWorkForTest();
        d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), odpTablePage(table))), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        // Counted: the 10,000 cells are made of one copy of the cell (2,000 characters read, not 20 million), and the rows are fitted to no more text than can be laid out in seconds.
        const deck::OdpImportWork after = deck::odpImportWorkForTest();
        QVERIFY2(after.cellCharsRead - before.cellCharsRead <= 2 * word.size(), qPrintable(QString::number(after.cellCharsRead - before.cellCharsRead)));
        QVERIFY2(after.cellCharsLaidOut - before.cellCharsLaidOut <= 60000, qPrintable(QString::number(after.cellCharsLaidOut - before.cellCharsLaidOut)));
        const TableItem *t = odpFirstTable(*d);
        QVERIFY(t);
        QCOMPARE(t->rows, 100);
        QCOMPARE(t->cols, 100);
        // A table keeps 100,000 characters of text: the first 50 cells have theirs, each its own, and the rest have none.
        int withText = 0;
        QSet<QString> stories;
        for (int i = 0; i < t->cells.size(); ++i) {
            stories.insert(t->cells[i].storyId);
            withText += d->storyDoc(t->cells[i].storyId)->toPlainText() == word;
        }
        QCOMPARE(withText, 50);
        QCOMPARE(int(stories.size()), 10000);
        QVERIFY(d->storyDoc(t->cell(0, 49).storyId)->toPlainText() == word);
        QVERIFY(d->storyDoc(t->cell(0, 50).storyId)->toPlainText().isEmpty());
        // A copy is independent of the cell it copies.
        QTextCursor cursor(d->storyDoc(t->cell(0, 1).storyId));
        cursor.insertText(QStringLiteral("z"));
        QCOMPARE(d->storyDoc(t->cell(0, 2).storyId)->toPlainText(), word);
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("more text")), qPrintable(skipped.join(QLatin1Char('\n'))));
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("great deal of text")), qPrintable(skipped.join(QLatin1Char('\n'))));
    }

    // A cell that a table repeats comes out as it would if each repeat were written out: its style (which a column may give), its
    // borders, its spans, and its text, across and down, and the picture of the whole is the same.
    void odpTableCellsThatRepeatAreTheCellsWrittenOut()
    {
        const QString cellStyles = QStringLiteral(
            "<style:style style:name=\"ce1\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#ffcc00\" fo:padding=\"0.2cm\" fo:border=\"0.05pt solid #cc0000\""
            " style:vertical-align=\"middle\"/></style:style>"
            "<style:style style:name=\"ce2\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#00ccff\" fo:padding=\"0.1cm\"/>"
            "<style:text-properties fo:font-weight=\"bold\" fo:font-size=\"20pt\"/></style:style>"
            "<style:style style:name=\"co1\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"4cm\"/></style:style>");
        const QString styles = odptest::sampleAutomaticStyles() + cellStyles;
        auto cell = [](const QString &text, const QString &attributes = QString()) { return QStringLiteral("<table:table-cell %1><text:p>%2</text:p></table:table-cell>").arg(attributes, text); };
        const QString columns = QStringLiteral("<table:table-column table:style-name=\"co1\" table:default-cell-style-name=\"ce1\" table:number-columns-repeated=\"2\"/>"
                                               "<table:table-column table:style-name=\"co1\" table:default-cell-style-name=\"ce2\"/>");
        // Three rows of a cell repeated three times, the third column in the other style; and a row whose first cell spans two columns and repeats.
        const QString repeated = columns + QStringLiteral("<table:table-row table:number-rows-repeated=\"3\">")
            + cell(QStringLiteral("x"), QStringLiteral("table:number-columns-repeated=\"3\"")) + QStringLiteral("</table:table-row>")
            + QStringLiteral("<table:table-row>") + cell(QStringLiteral("wide"), QStringLiteral("table:number-columns-spanned=\"2\" table:number-columns-repeated=\"2\""))
            + QStringLiteral("</table:table-row>");
        const QString oneRow = cell(QStringLiteral("x")) + cell(QStringLiteral("x")) + cell(QStringLiteral("x"));
        const QString written = columns + QStringLiteral("<table:table-row>") + oneRow + QStringLiteral("</table:table-row><table:table-row>") + oneRow
            + QStringLiteral("</table:table-row><table:table-row>") + oneRow + QStringLiteral("</table:table-row><table:table-row>")
            + cell(QStringLiteral("wide"), QStringLiteral("table:number-columns-spanned=\"2\"")) + cell(QStringLiteral("wide"), QStringLiteral("table:number-columns-spanned=\"2\""))
            + QStringLiteral("</table:table-row>");
        QString err;
        auto a = deck::importOdp(odptest::odpZip(odptest::odpContent(styles, odpTablePage(repeated))), &err);
        QVERIFY2(a, qPrintable(err));
        auto b = deck::importOdp(odptest::odpZip(odptest::odpContent(styles, odpTablePage(written))), &err);
        QVERIFY2(b, qPrintable(err));
        const TableItem *ta = odpFirstTable(*a), *tb = odpFirstTable(*b);
        QVERIFY(ta && tb);
        QCOMPARE(ta->rows, 4);
        QCOMPARE(ta->rows, tb->rows);
        QCOMPARE(ta->cols, tb->cols);
        QCOMPARE(ta->colW, tb->colW);
        QCOMPARE(ta->rowH, tb->rowH);
        for (int r = 0; r < ta->rows; ++r)
            for (int c = 0; c < ta->cols; ++c) {
                const TableCell &x = ta->cell(r, c), &y = tb->cell(r, c);
                const QString where = QStringLiteral("cell %1, %2").arg(r).arg(c);
                QVERIFY2(x.covered == y.covered && x.colSpan == y.colSpan && x.rowSpan == y.rowSpan, qPrintable(where));
                QVERIFY2(x.fill.type == y.fill.type && x.fill.color.rgbValue() == y.fill.color.rgbValue() && x.valign == y.valign && x.margins == y.margins, qPrintable(where));
                QVERIFY2(x.border.left.width == y.border.left.width && x.border.left.color.toString() == y.border.left.color.toString() && x.hyphenate == y.hyphenate, qPrintable(where));
                // (A place the row has no cell for has no story.)
                const QTextDocument *sa = a->storyDoc(x.storyId), *sb = b->storyDoc(y.storyId);
                QVERIFY2(bool(sa) == bool(sb), qPrintable(where));
                if (sa) {
                    QCOMPARE(sa->toPlainText(), sb->toPlainText());
                    QCOMPARE(sa->toHtml(), sb->toHtml());
                }
            }
        QCOMPARE(ta->cell(0, 0).fill.color.rgbValue(), QColor(0xFF, 0xCC, 0x00));
        QCOMPARE(ta->cell(2, 2).fill.color.rgbValue(), QColor(0x00, 0xCC, 0xFF));
        QVERIFY(ta->cell(3, 1).covered);
        QCOMPARE(ta->cell(3, 0).colSpan, 2);
        QCOMPARE(a->storyDoc(ta->cell(1, 1).storyId)->toPlainText(), QStringLiteral("x"));
        QVERIFY(ta->cell(0, 0).storyId != ta->cell(0, 1).storyId && ta->cell(0, 1).storyId != ta->cell(1, 1).storyId);
        // The same picture.
        LayoutCache cacheA, cacheB;
        PaintContext ca, cb;
        ca.doc = a.get();
        ca.cache = &cacheA;
        cb.doc = b.get();
        cb.cache = &cacheB;
        QVERIFY(Renderer::renderToImage(ca, 0, 0.5) == Renderer::renderToImage(cb, 0, 0.5));
    }

    // A table of more cells than 10,000 keeps its first rows (the ones that make up that many), with a note, where it was left out whole.
    void odpKeepsTheFirstRowsOfATableOfTooManyCells()
    {
        const QString table = QStringLiteral("<table:table-column table:number-columns-repeated=\"100\"/><table:table-row table:number-rows-repeated=\"101\">"
                                             "<table:table-cell table:number-columns-repeated=\"100\"><text:p>x</text:p></table:table-cell></table:table-row>");
        QString err;
        QStringList skipped;
        auto d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), odpTablePage(table))), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        const TableItem *t = odpFirstTable(*d);
        QVERIFY(t);
        QCOMPARE(t->rows, 100);
        QCOMPARE(t->cols, 100);
        QCOMPARE(d->storyDoc(t->cell(99, 99).storyId)->toPlainText(), QStringLiteral("x"));
        QVERIFY2(skipped.join(QLatin1Char('\n')).contains(QStringLiteral("10,000 cells")), qPrintable(skipped.join(QLatin1Char('\n'))));
        // A table with no cells at all is still left out.
        skipped.clear();
        d = deck::importOdp(odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), odpTablePage(QStringLiteral("<table:table-column/>")))), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(!odpFirstTable(*d));
        QVERIFY(!skipped.isEmpty());
    }

    // An open document presentation opens in a window and saves as itself, an .odp again: what it holds is written and read back. A
    // template of that kind (.otp) opened here is saved under a new name; one this window wrote is saved over.
    void windowSavesAnOpenDocumentPresentationAsItself()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.odp"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(odptest::sampleOdp());
        f.close();
        const QByteArray before = fileBytes(path);
        DeckWindow w;
        // What was left out (the slide's animation) is said when it opens.
        QString shown;
        QTimer::singleShot(0, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                shown = box->text() + box->informativeText();
                box->close();
            }
        });
        QVERIFY(w.openFile(path));
        QVERIFY2(shown.contains(QStringLiteral("animation effect")), qPrintable(shown));
        QCOMPARE(int(w.editor()->doc()->pages.size()), 4);
        QCOMPARE(w.editor()->filePath(), path);
        QVERIFY(!w.editor()->isModified());
        w.newSlide();
        // Save writes to the file it came from without asking.
        bool asked = false;
        w.setSavePathChooser([&](const QString &, const QString &) {
            asked = true;
            return QString();
        });
        QVERIFY(w.save());
        QVERIFY(!asked);
        QVERIFY(!w.editor()->isModified());
        QCOMPARE(w.editor()->filePath(), path);
        QVERIFY(fileBytes(path) != before);
        QVERIFY(deck::looksLikeOpenDocument(fileBytes(path).left(128)));
        QString err;
        auto back = deck::importAnyPresentationFile(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(int(back->pages.size()), 5);
        QCOMPARE(textOf(*back, *back->pages[0]->items[0]), QStringLiteral("Quarterly results"));
        QCOMPARE(deck::notesText(*back, *back->pages[0]), QStringLiteral("Say hello first\nThen the numbers"));
        // The shapes, the table, and the picture are in what was written.
        int tables = 0, pictures = 0, shapes = 0;
        for (const auto &page : back->pages)
            walkItems(page->items, [&](const ItemPtr &it) {
                tables += it->type() == ItemType::Table;
                pictures += it->type() == ItemType::Picture;
                shapes += it->type() == ItemType::Shape;
            });
        QCOMPARE(tables, 1);
        QCOMPARE(pictures, 3);
        QVERIFY(shapes >= 4);
        // Save As offers the open document types beside the others, and suggests an .odp for this file.
        QStringList suggestions, filters;
        w.setSavePathChooser([&](const QString &suggested, const QString &filter) {
            suggestions << suggested;
            filters << filter;
            return QString();
        });
        QVERIFY(!w.saveAs());
        QCOMPARE(suggestions, QStringList{path});
        QVERIFY2(filters[0].contains(QStringLiteral("*.odp")), qPrintable(filters[0]));
        // A name typed without an ending gets the one the chosen type has.
        w.setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("typed")); });
        QVERIFY(w.saveAs());
        QCOMPARE(w.editor()->filePath(), dir.filePath(QStringLiteral("typed.odp")));
        QVERIFY(deck::looksLikeOpenDocument(fileBytes(w.editor()->filePath()).left(128)));
        // A template this window wrote is saved over when saved again; the one it came from is not.
        const QString mine = dir.filePath(QStringLiteral("mine.otp"));
        QVERIFY(w.saveTo(mine));
        w.newSlide();
        QVERIFY(w.save());
        QVERIFY(!w.editor()->isModified());
        QCOMPARE(int(deck::importAnyPresentationFile(mine, &err)->pages.size()), 6);
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(fileBytes(mine), zip, &err));
        QVERIFY(zip.value(QStringLiteral("mimetype")).endsWith("presentation-template"));
        DeckWindow v;
        QVERIFY(v.openFile(mine));
        v.newSlide();
        const QByteArray templateBytes = fileBytes(mine);
        QStringList asks;
        v.setSavePathChooser([&](const QString &suggested, const QString &) {
            asks << suggested;
            return QString();
        });
        QVERIFY(!v.save());
        QCOMPARE(asks, QStringList{dir.filePath(QStringLiteral("mine.odp"))});
        QCOMPARE(fileBytes(mine), templateBytes);
        v.editor()->markSaved();
        w.editor()->markSaved();
        // The files are gone with the folder; the list of recent ones doesn't keep them for the tests after this.
        for (const QString &name : {QStringLiteral("talk.odp"), QStringLiteral("typed.odp"), QStringLiteral("mine.otp")}) Settings::get().removeRecentFile(dir.filePath(name));
    }

    // An old binary presentation (.ppt) is read, never written over: it is saved under a new name, a .pptx.
    void windowSavesAnOldBinaryPresentationAsANewOne()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("talk.ppt"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(buildPpt());
        f.close();
        const QByteArray before = fileBytes(path);
        DeckWindow w;
        // (a timer of this test's own: when no box comes up, a free-standing one would stay due and close the next test's box)
        QTimer closeBox;
        closeBox.setSingleShot(true);
        connect(&closeBox, &QTimer::timeout, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) box->close();
        });
        closeBox.start(0);
        QVERIFY(w.openFile(path));
        w.newSlide();
        QStringList asked;
        w.setSavePathChooser([&](const QString &suggested, const QString &) {
            asked << suggested;
            return QString();
        });
        QVERIFY(!w.save());
        QCOMPARE(asked, QStringList{dir.filePath(QStringLiteral("talk.pptx"))});
        QCOMPARE(fileBytes(path), before);
        w.editor()->markSaved();
        Settings::get().removeRecentFile(path);
    }

    // A run with the older Shadow property and an effect list with a shadow has its .odp text shadow once: the file is well formed.
    void odpWritesATextShadowOnceAndIsWellFormed()
    {
        auto d = deck::newPresentation();
        deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        auto t = std::make_shared<TextItem>();
        t->rect = QRectF(20, 20, 300, 100);
        t->storyId = d->createStory();
        QTextCursor c(d->storyDoc(t->storyId));
        QTextCharFormat cf;
        cf.setFontPointSize(20);
        cf.setProperty(tp::Shadow, true);
        cf.setProperty(tp::TextFx, shadowOf(QColor(0, 0, 0), 3, 4, 90).toJson());
        c.insertText(QStringLiteral("Both"), cf);
        d->pages[1]->items.push_back(t);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        QDomDocument dom;
        QString why;
        QVERIFY2(office::parseXml(zip.value(QStringLiteral("content.xml")), &dom, &why), qPrintable(why));
        QVERIFY2(QString::fromUtf8(zip.value(QStringLiteral("content.xml"))).count(QStringLiteral("fo:text-shadow=\"0.00pt 4.00pt\"")) >= 1, "the list's shadow");
        QVERIFY(!QString::fromUtf8(zip.value(QStringLiteral("content.xml"))).contains(QStringLiteral("fo:text-shadow=\"1pt 1pt\"")));
    }

    // ---- equations as formula objects

    static QVector<const EquationItem *> equationsOf(const Document &d)
    {
        QVector<const EquationItem *> out;
        for (const auto &page : d.pages)
            for (const auto &it : page->items)
                if (it->type() == ItemType::Equation) out << static_cast<const EquationItem *>(it.get());
        return out;
    }
    static std::shared_ptr<EquationItem> anEquation(const QString &linear, double x)
    {
        auto eq = std::make_shared<EquationItem>();
        eq->markup = office::wml::equationMarkup(linear);
        eq->linear = linear;
        eq->rect = QRectF(x, 50, 120, 60);
        return eq;
    }
    static QByteArray mathDeck(const QStringList &objects, const QMap<QString, QByteArray> &parts)
    {
        QString frames;
        for (const QString &o : objects)
            frames += QStringLiteral("<draw:frame draw:style-name=\"gr5\" draw:layer=\"layout\" svg:width=\"200pt\" svg:height=\"80pt\" svg:x=\"1cm\" svg:y=\"1cm\"><draw:object xlink:href=\"./%1\"/>"
                                     "<draw:image xlink:href=\"ObjectReplacements/%1.png\"/></draw:frame>").arg(o);
        return odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + frames + QStringLiteral("</draw:page>")),
                               odptest::odpStyles(), parts);
    }
    static QByteArray aPng()
    {
        QByteArray png;
        QImage image(4, 4, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        return png;
    }
    static QByteArray hello() { return "<math xmlns=\"http://www.w3.org/1998/Math/MathML\"><mfrac><mi>p</mi><mi>q</mi></mfrac></math>"; }

    // An equation is saved as a formula object, opens as the same equation, and saving it again makes the same parts.
    void anEquationIsAFormulaObjectInAnOdp()
    {
        QString err;
        auto d = deck::importOdp(odptest::sampleOdp(), &err);
        QVERIFY2(d, qPrintable(err));
        const int existing = int(equationsOf(*d).size());
        d->pages[0]->items.push_back(anEquation(QStringLiteral("a/b + x^2"), 40));
        d->pages[0]->items.push_back(anEquation(QStringLiteral("sqrt(x)"), 200));
        QStringList notes;
        const QByteArray odp = deck::exportOdp(*d, false, &err, &notes);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(odp, parts, &err));
        QVERIFY(parts.value(QStringLiteral("content.xml")).contains("<draw:object"));
        QVERIFY(parts.value(QStringLiteral("Object 1/content.xml")).contains("MathML"));
        QVERIFY(parts.value(QStringLiteral("Object 2/content.xml")).contains("MathML"));
        QVERIFY(parts.value(QStringLiteral("ObjectReplacements/Object 1.png")).startsWith("\x89PNG"));
        QVERIFY(parts.value(QStringLiteral("META-INF/manifest.xml")).contains("application/vnd.oasis.opendocument.formula"));
        QVERIFY2(!notes.join(QLatin1Char('|')).contains(QLatin1String("quation")), qPrintable(notes.join(QLatin1Char('|'))));
        auto back = deck::importOdp(odp, &err);
        QVERIFY2(back, qPrintable(err));
        const auto eqs = equationsOf(*back);
        QCOMPARE(eqs.size(), existing + 2);
        QCOMPARE(office::wml::equationLine(eqs[existing]->markup), office::wml::equationLine(anEquation(QStringLiteral("a/b + x^2"), 0)->markup));
        QCOMPARE(office::wml::equationLine(eqs[existing + 1]->markup), office::wml::equationLine(anEquation(QStringLiteral("sqrt(x)"), 0)->markup));
        QVERIFY(std::abs(eqs[existing]->rect.width() - 120) < 0.5 && std::abs(eqs[existing]->rect.height() - 60) < 0.5);
        const QByteArray again = deck::exportOdp(*back, false, &err);
        QMap<QString, QByteArray> second;
        QVERIFY(readZip(again, second, &err));
        QCOMPARE(QStringList(second.keys()), QStringList(parts.keys()));
    }

    void aHandWrittenFormulaObjectIsAnEquationOnTheSlide()
    {
        QString err;
        auto d = deck::importOdp(mathDeck({QStringLiteral("Object 1")}, {{QStringLiteral("Object 1/content.xml"), hello()}, {QStringLiteral("ObjectReplacements/Object 1.png"), aPng()}}), &err);
        QVERIFY2(d, qPrintable(err));
        const auto eqs = equationsOf(*d);
        QCOMPARE(eqs.size(), 1);
        QCOMPARE(office::wml::equationLine(eqs[0]->markup), office::wml::equationLine(office::wml::equationMarkupDeclared(office::mathObjectToOmml(hello()))));
        QVERIFY(!eqs[0]->markup.isEmpty());
    }

    // A document with a script, a link, or a root that is not MathML is not an equation: the frame is its picture.
    void aFormulaObjectThatRunsOrLinksOrIsNotMathIsItsPictureOnTheSlide()
    {
        const QByteArray script = "<math xmlns=\"http://www.w3.org/1998/Math/MathML\"><mi>x</mi><script>alert(1)</script></math>";
        const QByteArray link = "<math xmlns=\"http://www.w3.org/1998/Math/MathML\"><mi href=\"http://example.com/\">x</mi></math>";
        const QByteArray other = "<svg xmlns=\"http://www.w3.org/2000/svg\"><mi>x</mi></svg>";
        for (const QByteArray &bad : {script, link, other}) {
            QString err;
            auto d = deck::importOdp(mathDeck({QStringLiteral("Object 1")}, {{QStringLiteral("Object 1/content.xml"), bad}, {QStringLiteral("ObjectReplacements/Object 1.png"), aPng()}}), &err);
            QVERIFY2(d, qPrintable(err));
            QVERIFY2(equationsOf(*d).isEmpty(), bad.constData());
            int pictures = 0;
            for (const auto &it : d->pages[0]->items) pictures += it->type() == ItemType::Picture;
            QVERIFY2(pictures >= 1, bad.constData());
        }
    }

    // At most 2,000 formula objects are read and written, and 16 MB of their documents.
    void formulaObjectsOfASlideAreHeldToTheirLimits()
    {
        QString err;
        QStringList objects;
        for (int i = 0; i < 2000 + 1; ++i) objects << QStringLiteral("Object 1");
        auto d = deck::importOdp(mathDeck(objects, {{QStringLiteral("Object 1/content.xml"), hello()}, {QStringLiteral("ObjectReplacements/Object 1.png"), aPng()}}), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(equationsOf(*d).size(), 2000);
        // Written: 2,001 equations make 2,000 objects; the last is a picture.
        auto made = deck::newPresentation();
        for (int i = 0; i < 2000 + 1; ++i) made->pages[0]->items.push_back(anEquation(QStringLiteral("x"), i % 400));
        QStringList notes;
        const QByteArray odp = deck::exportOdp(*made, false, &err, &notes);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(odp, parts, &err));
        int formulas = 0;
        for (const QString &k : parts.keys())
            if (k.startsWith(QLatin1String("Object ")) && k.endsWith(QLatin1String("/content.xml"))) ++formulas;
        QCOMPARE(formulas, 2000);
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QLatin1String("quations")), qPrintable(notes.join(QLatin1Char('|'))));
        // Read: documents of about a megabyte each: 16 fit in 16 MB.
        QByteArray big = hello();
        big.insert(big.size() - 7, "<!--" + QByteArray(999000, 'x') + "-->");
        QStringList many;
        for (int i = 0; i < 20; ++i) many << QStringLiteral("Object 1");
        auto heavy = deck::importOdp(mathDeck(many, {{QStringLiteral("Object 1/content.xml"), big}, {QStringLiteral("ObjectReplacements/Object 1.png"), aPng()}}), &err);
        QVERIFY2(heavy, qPrintable(err));
        QCOMPARE(equationsOf(*heavy).size(), int((16 << 20) / big.size()));
    }

    // ---- embedded objects of other kinds

    static QByteArray blobOf(int seed, int size)
    {
        QByteArray b;
        for (int i = 0; i < size; ++i) b.append(char((i * 31 + seed * 7) & 0xFF));
        return b;
    }

    static QString objectFrame(const QString &object, bool binary, int i = 0, bool picture = true)
    {
        return QStringLiteral("<draw:frame draw:style-name=\"gr5\" draw:name=\"O%3\" draw:layer=\"layout\" svg:width=\"200pt\" svg:height=\"80pt\" svg:x=\"%4pt\" svg:y=\"%5pt\"><draw:%1 xlink:href=\"./%2\"/>%6</draw:frame>")
            .arg(binary ? QStringLiteral("object-ole") : QStringLiteral("object"), object).arg(i).arg(10 + (i % 10) * 20).arg(10 + (i % 10) * 20)
            .arg(picture ? QStringLiteral("<draw:image xlink:href=\"ObjectReplacements/%1.png\"/>").arg(object) : QString());
    }

    static QByteArray objectDeck(const QString &frames, const QMap<QString, QByteArray> &parts, const QMap<QString, QString> &types)
    {
        QString manifest = QStringLiteral("<?xml version=\"1.0\"?><manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\"><manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.presentation\"/>");
        for (auto it = types.cbegin(); it != types.cend(); ++it) manifest += QStringLiteral("<manifest:file-entry manifest:full-path=\"%1\" manifest:media-type=\"%2\"/>").arg(it.key(), it.value());
        manifest += QStringLiteral("</manifest:manifest>");
        return odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + frames + QStringLiteral("</draw:page>")),
                               odptest::odpStyles(), parts, "application/vnd.oasis.opendocument.presentation", manifest);
    }

    static void twoObjectParts(QMap<QString, QByteArray> *parts, QMap<QString, QString> *types)
    {
        parts->insert(QStringLiteral("Object 1"), blobOf(1, 3000));
        types->insert(QStringLiteral("Object 1"), QStringLiteral("application/vnd.sun.star.oleobject"));
        parts->insert(QStringLiteral("Object 2/content.xml"), "<?xml version=\"1.0\"?><office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\"><office:body><office:drawing/></office:body></office:document-content>");
        parts->insert(QStringLiteral("Object 2/Pictures/a.png"), aPng());
        parts->insert(QStringLiteral("Object 2/Inner/data.bin"), blobOf(2, 500));
        types->insert(QStringLiteral("Object 2/"), QStringLiteral("application/vnd.oasis.opendocument.graphics"));
        types->insert(QStringLiteral("Object 2/content.xml"), QStringLiteral("text/xml"));
        types->insert(QStringLiteral("Object 2/Pictures/a.png"), QStringLiteral("image/png"));
        types->insert(QStringLiteral("Object 2/Inner/"), QStringLiteral("application/x-inner"));
        types->insert(QStringLiteral("Object 2/Inner/data.bin"), QStringLiteral("application/octet-stream"));
        parts->insert(QStringLiteral("ObjectReplacements/Object 1.png"), aPng());
        parts->insert(QStringLiteral("ObjectReplacements/Object 2.png"), aPng());
    }

    static QMap<QString, QString> manifestTypesOf(const QMap<QString, QByteArray> &parts)
    {
        QMap<QString, QString> out;
        const QHash<QString, QString> types = office::ole::odfManifestTypes(parts.value(QStringLiteral("META-INF/manifest.xml")));
        for (auto it = types.cbegin(); it != types.cend(); ++it) out.insert(it.key(), it.value());
        return out;
    }

    static int objectEntriesOf(const Document &d)
    {
        int n = 0;
        for (const auto &page : d.pages)
            for (const QJsonValue &v : page->props.value(QStringLiteral("charts")).toArray())
                if (v.toObject().value(QStringLiteral("kind")).toString() == QLatin1String("object")) ++n;
        return n;
    }

    // A binary object of another program and a sub-document object: the picture shows, and saving writes every part byte for byte, with the manifest entries they had.
    void foreignObjectsSurviveAnOdpWithAllTheirParts()
    {
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        twoObjectParts(&parts, &types);
        QString err;
        QStringList skipped;
        auto d = deck::importOdp(objectDeck(objectFrame(QStringLiteral("Object 1"), true, 0) + objectFrame(QStringLiteral("Object 2"), false, 1), parts, types), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(objectEntriesOf(*d), 2);
        int pictures = 0;
        for (const auto &it : d->pages[0]->items)
            if (it->type() == ItemType::Picture) ++pictures;
        QCOMPARE(pictures, 2);   // (each shows its picture)
        QVERIFY2(!skipped.join(QLatin1Char('|')).contains(QLatin1String("mbedded")), qPrintable(skipped.join(QLatin1Char('|'))));
        QStringList notes;
        const QByteArray out = deck::exportOdp(*d, false, &err, &notes);
        QVERIFY2(!out.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> got;
        QVERIFY(jp::readZip(out, got));
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
            if (it.key().startsWith(QLatin1String("ObjectReplacements/"))) continue;
            QVERIFY2(got.contains(it.key()), qPrintable(it.key()));
            QVERIFY2(got.value(it.key()) == it.value(), qPrintable(it.key()));
        }
        const QMap<QString, QString> gotTypes = manifestTypesOf(got);
        for (auto it = types.cbegin(); it != types.cend(); ++it) QVERIFY2(gotTypes.value(it.key()) == it.value(), qPrintable(it.key() + QStringLiteral(" ") + gotTypes.value(it.key())));
        for (auto it = gotTypes.cbegin(); it != gotTypes.cend(); ++it)
            if (it.key() != QLatin1String("/") && !it.key().endsWith(QLatin1Char('/'))) QVERIFY2(got.contains(it.key()), qPrintable(it.key()));
        for (auto it = got.cbegin(); it != got.cend(); ++it)
            if (it.key() != QLatin1String("mimetype") && it.key() != QLatin1String("META-INF/manifest.xml")) QVERIFY2(gotTypes.contains(it.key()), qPrintable(it.key()));
        const QByteArray content = got.value(QStringLiteral("content.xml"));
        QVERIFY2(content.contains("<draw:object-ole xlink:href=\"./Object 1\"") && content.contains("<draw:object xlink:href=\"./Object 2\""), content.right(1500).constData());
        QVERIFY(!notes.join(QLatin1Char('|')).contains(QLatin1String("mbedded")));
        // Saved again: the same parts.
        auto back = deck::importOdp(out, &err);
        QVERIFY2(back, qPrintable(err));
        const QByteArray twice = deck::exportOdp(*back, false, &err);
        QMap<QString, QByteArray> gotTwice;
        QVERIFY(jp::readZip(twice, gotTwice));
        QCOMPARE(QStringList(gotTwice.keys()), QStringList(got.keys()));
        QCOMPARE(manifestTypesOf(gotTwice), gotTypes);
        for (auto it = got.cbegin(); it != got.cend(); ++it)
            if (it.key().startsWith(QLatin1String("Object"))) QVERIFY2(gotTwice.value(it.key()) == it.value(), qPrintable(it.key()));
    }

    // Past the count nothing more is inflated; the others are their pictures.
    void objectsOfASlidePastTheCountAreNotInflated()
    {
        struct Guard { ~Guard() { office::ole::resetLimits(); } } guard;
        office::ole::Limits l = office::ole::limits();
        l.objects = 3;
        office::ole::setLimits(l);
        QString frames;
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        for (int i = 1; i <= 8; ++i) {
            frames += objectFrame(QStringLiteral("Object %1").arg(i), true, i);
            parts.insert(QStringLiteral("Object %1").arg(i), blobOf(i, 100));
            types.insert(QStringLiteral("Object %1").arg(i), QStringLiteral("application/vnd.sun.star.oleobject"));
            parts.insert(QStringLiteral("ObjectReplacements/Object %1.png").arg(i), aPng());
        }
        const qint64 before = office::ole::odfObjectTestHooks().objectReads.load();
        QString err;
        QStringList skipped;
        auto d = deck::importOdp(objectDeck(frames, parts, types), &err, &skipped);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(office::ole::odfObjectTestHooks().objectReads.load() - before, qint64(3));
        QCOMPARE(objectEntriesOf(*d), 3);
        QVERIFY2(skipped.join(QLatin1Char('|')).contains(QLatin1String("mbedded objects past")), qPrintable(skipped.join(QLatin1Char('|'))));
    }

    // ... and past the bytes.
    void objectsOfASlidePastTheBytesAreNotInflated()
    {
        struct Guard { ~Guard() { office::ole::resetLimits(); } } guard;
        office::ole::Limits l = office::ole::limits();
        l.totalBytes = 5000;
        l.objectBytes = 4000;
        office::ole::setLimits(l);
        QString frames;
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        for (int i = 1; i <= 7; ++i) {
            frames += objectFrame(QStringLiteral("Object %1").arg(i), true, i);
            parts.insert(QStringLiteral("Object %1").arg(i), blobOf(i, i == 7 ? 4500 : 2000));
            types.insert(QStringLiteral("Object %1").arg(i), QStringLiteral("application/vnd.sun.star.oleobject"));
            parts.insert(QStringLiteral("ObjectReplacements/Object %1.png").arg(i), aPng());
        }
        const qint64 before = office::ole::odfObjectTestHooks().objectReads.load();
        QString err;
        auto d = deck::importOdp(objectDeck(frames, parts, types), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(office::ole::odfObjectTestHooks().objectReads.load() - before, qint64(2));
        QCOMPARE(objectEntriesOf(*d), 2);
    }

    // A part a thousand frames name is read once.
    void anObjectAThousandFramesNameIsReadOnce()
    {
        QString frames;
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        parts.insert(QStringLiteral("Object 1/content.xml"), "<?xml version=\"1.0\"?><office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\"/>");
        types.insert(QStringLiteral("Object 1/"), QStringLiteral("application/vnd.oasis.opendocument.graphics"));
        parts.insert(QStringLiteral("ObjectReplacements/Object 1.png"), aPng());
        for (int i = 0; i < 1000; ++i) frames += objectFrame(QStringLiteral("Object 1"), false, i);
        const qint64 before = office::ole::odfObjectTestHooks().inflatedParts.load();
        QString err;
        auto d = deck::importOdp(objectDeck(frames, parts, types), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(office::ole::odfObjectTestHooks().inflatedParts.load() - before, qint64(1));   // (counted where the part is really inflated)
        QCOMPARE(objectEntriesOf(*d), 1000);
        // (written back, the package is one folder)
        const QByteArray out = deck::exportOdp(*d, false, &err);
        QMap<QString, QByteArray> got;
        QVERIFY(jp::readZip(out, got));
        int folders = 0;
        for (const QString &n : got.keys())
            if (n.startsWith(QLatin1String("Object")) && n.endsWith(QLatin1String("/content.xml"))) ++folders;
        QCOMPARE(folders, 1);
    }

    // An object folder with entries that climb out of it writes nothing outside it.
    void aHostileObjectFolderOfASlideWritesNothingOutsideIt()
    {
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        parts.insert(QStringLiteral("Object 1/content.xml"), "<x/>");
        parts.insert(QStringLiteral("Object 1/../../evil.xml"), "evil");
        parts.insert(QStringLiteral("Object 1/..\\evil2.xml"), "evil");
        types.insert(QStringLiteral("Object 1/"), QStringLiteral("application/vnd.oasis.opendocument.graphics"));
        parts.insert(QStringLiteral("ObjectReplacements/Object 1.png"), aPng());
        QString err;
        auto d = deck::importOdp(objectDeck(objectFrame(QStringLiteral("Object 1"), false), parts, types), &err);
        QVERIFY2(d, qPrintable(err));
        const QByteArray out = deck::exportOdp(*d, false, &err);
        QMap<QString, QByteArray> got;
        QVERIFY(jp::readZip(out, got));
        for (const QString &n : got.keys())
            QVERIFY2(!n.contains(QLatin1String("..")) && !n.contains(QLatin1Char('\\')) && !n.startsWith(QLatin1Char('/')) && !n.contains(QLatin1String("evil")), qPrintable(n));
    }

    // The text of an object's bytes is made once however many frames name it (and the page's list is added to in place): 2000 frames, one text.
    void anObjectTwoThousandFramesNameIsEncodedOnce()
    {
        QString frames;
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        parts.insert(QStringLiteral("Object 1"), blobOf(9, 5000));
        types.insert(QStringLiteral("Object 1"), QStringLiteral("application/vnd.sun.star.oleobject"));
        parts.insert(QStringLiteral("ObjectReplacements/Object 1.png"), aPng());
        for (int i = 0; i < 2000; ++i) frames += objectFrame(QStringLiteral("Object 1"), true, i);
        const qint64 before = office::ole::odfObjectTestHooks().encodes.load(), partsBefore = office::ole::odfObjectTestHooks().inflatedParts.load();
        QString err;
        auto d = deck::importOdp(objectDeck(frames, parts, types), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(objectEntriesOf(*d), 2000);
        QCOMPARE(office::ole::odfObjectTestHooks().encodes.load() - before, qint64(1));
        QCOMPARE(office::ole::odfObjectTestHooks().inflatedParts.load() - partsBefore, qint64(1));
    }

    // An object of a file that is not one of ours has no program ID in the deck: the form and the media type are fields of its entry.
    void anOdfObjectOfASlideHasItsFormNotAProgramId()
    {
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        twoObjectParts(&parts, &types);
        QString err;
        auto d = deck::importOdp(objectDeck(objectFrame(QStringLiteral("Object 1"), true, 0) + objectFrame(QStringLiteral("Object 2"), false, 1), parts, types), &err);
        QVERIFY2(d, qPrintable(err));
        QMap<QString, QJsonObject> byPart;
        for (const QJsonValue &v : d->pages[0]->props.value(QStringLiteral("charts")).toArray())
            if (v.toObject().value(QStringLiteral("kind")).toString() == QLatin1String("object")) byPart.insert(v.toObject().value(QStringLiteral("part")).toString(), v.toObject());
        QCOMPARE(byPart.size(), 2);
        const QJsonObject binary = byPart.value(QStringLiteral("Object 1")), folder = byPart.value(QStringLiteral("Object 2"));
        QCOMPARE(binary.value(QStringLiteral("odf")).toString(), QStringLiteral("binary"));
        QCOMPARE(binary.value(QStringLiteral("mediaType")).toString(), QStringLiteral("application/vnd.sun.star.oleobject"));
        QCOMPARE(folder.value(QStringLiteral("odf")).toString(), QStringLiteral("folder"));
        QCOMPARE(folder.value(QStringLiteral("mediaType")).toString(), QStringLiteral("application/vnd.oasis.opendocument.graphics"));
        QVERIFY(binary.value(QStringLiteral("progId")).toString().isEmpty() && folder.value(QStringLiteral("progId")).toString().isEmpty());
    }

    // An object kept from an .odp is not written as an OOXML object part when the deck is saved as a .pptx: it is its picture, with the note said once.
    void anOdfObjectOfASlideIsItsPictureInAPptx()
    {
        QMap<QString, QByteArray> parts;
        QMap<QString, QString> types;
        twoObjectParts(&parts, &types);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString odp = dir.filePath(QStringLiteral("in.odp")), pptx = dir.filePath(QStringLiteral("out.pptx"));
        QFile f(odp);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(objectDeck(objectFrame(QStringLiteral("Object 1"), true, 0) + objectFrame(QStringLiteral("Object 2"), false, 1), parts, types));
        f.close();
        DeckWindow w;
        w.setNotifier([](const QString &, const QString &) {});   // (a save that leaves something out says so in a notice)
        QVERIFY(w.openFile(odp));
        QVERIFY(w.saveTo(pptx, true));
        QMap<QString, QByteArray> zip;
        QString err;
        QVERIFY2(jp::readZip(fileBytes(pptx), zip, &err), qPrintable(err));
        for (const QString &n : zip.keys()) QVERIFY2(!n.contains(QLatin1String("embeddings")), qPrintable(n));
        for (const QByteArray &body : zip)
            QVERIFY(!body.contains("<p:oleObj") && !body.contains("jo:odf"));
        auto back = deck::importAnyPresentationFile(pptx, &err);
        QVERIFY2(back, qPrintable(err));
        int pictures = 0;
        walkItems(back->pages[0]->items, [&](const auto &it) { pictures += it->type() == ItemType::Picture; });
        QCOMPARE(pictures, 2);
        // (the note a save gathers is said once, however many objects there are)
        QStringList skipped;
        QVERIFY2(deck::saveAnyPresentationFile(*w.editor()->doc(), dir.filePath(QStringLiteral("again.pptx")), &err, &skipped), qPrintable(err));
        int notes = 0;
        for (const QString &t : skipped) notes += t.contains(QStringLiteral("saved as pictures"));
        QCOMPARE(notes, 1);
        QCOMPARE(skipped.size(), 1);
    }

    // A deck with no objects saves no part of an object.
    void aDeckWithoutObjectsSavesNoObjectParts()
    {
        QString err;
        auto d = deck::newPresentation();
        const QByteArray out = deck::exportOdp(*d, false, &err);
        QMap<QString, QByteArray> got;
        QVERIFY(jp::readZip(out, got));
        for (const QString &n : got.keys()) QVERIFY2(!n.startsWith(QLatin1String("Object")), qPrintable(n));
    }

    // A formula object that is refused is inflated once, not again for each frame that names it.
    void aRefusedFormulaObjectOfASlideIsInflatedOnce()
    {
        const QByteArray script = "<math xmlns=\"http://www.w3.org/1998/Math/MathML\"><mi>x</mi><script>alert(1)</script></math>";
        QStringList objects;
        for (int i = 0; i < 1000; ++i) objects << QStringLiteral("Object 1");
        const QByteArray odp = mathDeck(objects, {{QStringLiteral("Object 1/content.xml"), script}, {QStringLiteral("ObjectReplacements/Object 1.png"), aPng()}});
        const qint64 before = office::mathObjectTestHooks().objectReads.load();
        QString err;
        auto d = deck::importOdp(odp, &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(office::mathObjectTestHooks().objectReads.load() - before, qint64(1));
    }

    // The count and the bytes are looked at before a document is inflated: 2,500 objects of their own inflate 2,000, and 20 of a megabyte inflate 16.
    void formulaObjectsOfASlidePastTheLimitsAreNotInflated()
    {
        QString err;
        QStringList objects;
        QMap<QString, QByteArray> parts;
        for (int i = 1; i <= 2500; ++i) {
            objects << QStringLiteral("Object %1").arg(i);
            parts.insert(QStringLiteral("Object %1/content.xml").arg(i), hello());
            parts.insert(QStringLiteral("ObjectReplacements/Object %1.png").arg(i), aPng());
        }
        qint64 before = office::mathObjectTestHooks().objectReads.load();
        auto d = deck::importOdp(mathDeck(objects, parts), &err);
        QVERIFY2(d, qPrintable(err));
        QCOMPARE(office::mathObjectTestHooks().objectReads.load() - before, qint64(2000));
        QByteArray big = hello();
        big.insert(big.size() - 7, "<!--" + QByteArray(999000, 'x') + "-->");
        objects.clear();
        parts.clear();
        for (int i = 1; i <= 20; ++i) {
            objects << QStringLiteral("Object %1").arg(i);
            parts.insert(QStringLiteral("Object %1/content.xml").arg(i), big);
            parts.insert(QStringLiteral("ObjectReplacements/Object %1.png").arg(i), aPng());
        }
        before = office::mathObjectTestHooks().objectReads.load();
        auto heavy = deck::importOdp(mathDeck(objects, parts), &err);
        QVERIFY2(heavy, qPrintable(err));
        QCOMPARE(office::mathObjectTestHooks().objectReads.load() - before, qint64((16 << 20) / big.size()));
    }

    // A chart made by another suite declares the math namespace on its root: it is not inflated as a formula first (one inflate for the chart, whatever number of frames).
    void aChartThatDeclaresMathIsNotInflatedAsAFormula()
    {
        const QByteArray chart = "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:chart=\"urn:oasis:names:tc:opendocument:xmlns:chart:1.0\" "
                                 "xmlns:math=\"http://www.w3.org/1998/Math/MathML\"><office:body><office:chart><chart:chart chart:class=\"chart:bar\"/></office:chart></office:body></office:document-content>";
        QString frames;
        for (int i = 0; i < 300; ++i)
            frames += QStringLiteral("<draw:frame draw:style-name=\"gr5\" draw:layer=\"layout\" svg:width=\"200pt\" svg:height=\"80pt\" svg:x=\"1cm\" svg:y=\"1cm\"><draw:object xlink:href=\"./Object 1\"/><draw:image xlink:href=\"ObjectReplacements/Object 1.png\"/></draw:frame>");
        const QByteArray odp = odptest::odpZip(odptest::odpContent(odptest::sampleAutomaticStyles(), QStringLiteral("<draw:page draw:name=\"p\" draw:style-name=\"dp1\" draw:master-page-name=\"Default\">") + frames + QStringLiteral("</draw:page>")),
                                               odptest::odpStyles(), {{QStringLiteral("Object 1/content.xml"), chart}});
        const qint64 before = office::mathObjectTestHooks().objectReads.load();
        QString err;
        auto d = deck::importOdp(odp, &err);
        QVERIFY2(d, qPrintable(err));
        QVERIFY(equationsOf(*d).isEmpty());
        QCOMPARE(office::mathObjectTestHooks().objectReads.load() - before, qint64(1));
    }

    // An equation's color is kept in its formula document and comes back.
    void anEquationKeepsItsColorThroughAnOdp()
    {
        QString err;
        auto d = deck::newPresentation();
        auto eq = anEquation(QStringLiteral("x+y"), 40);
        eq->fill = Fill::solid(ColorRef::rgb(QColor(200, 30, 20)));
        d->pages[0]->items.push_back(eq);
        const QByteArray odp = deck::exportOdp(*d, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(odp, &err);
        QVERIFY2(back, qPrintable(err));
        const auto eqs = equationsOf(*back);
        QCOMPARE(eqs.size(), 1);
        QCOMPARE(eqs[0]->fill.color.resolve(back->colors), QColor(200, 30, 20));
    }

private:
    // The pictures a presentation's charts are, in order, as the SVG each one is.
    static QVector<QByteArray> chartPictures(const Document &d)
    {
        QVector<QByteArray> out;
        for (const auto &page : d.pages)
            for (const auto &it : page->items)
                if (it->type() == ItemType::Picture && d.images.value(static_cast<const PictureItem *>(it.get())->imageId).format == QLatin1String("svg"))
                    out << d.images.value(static_cast<const PictureItem *>(it.get())->imageId).bytes;
        return out;
    }
    static QStringList textsOf(const QByteArray &svg)
    {
        QStringList texts;
        static const QRegularExpression textEl(QStringLiteral("<text[^>]*>([^<]*)</text>"));
        const QString s = QString::fromUtf8(svg);
        for (auto m = textEl.globalMatch(s); m.hasNext();) texts << m.next().captured(1).trimmed();
        return texts;
    }

private Q_SLOTS:

    // The other suite can't say a picture fill's changes of colors, so a fill with them is written as the picture those changes make (not as the
    // picture they were made to), and so is a picture with them: bytes, not words, are what it can keep. A fill with none is the picture as it is.
    void odpWritesWhatTheEffectsOfAPictureMake()
    {
        QString err;
        // A background with a duotone, and a picture with one.
        Parts p = samplePptx();
        const QString duotone = QStringLiteral("<a:duotone><a:srgbClr val=\"000080\"/><a:srgbClr val=\"FFFF00\"/></a:duotone>");
        p.data["/ppt/slides/slide2.xml"].xml.replace("<p:bg><p:bgPr><a:solidFill><a:srgbClr val=\"112233\"/></a:solidFill><a:effectLst/></p:bgPr></p:bg>",
                                                     QStringLiteral("<p:bg><p:bgPr><a:blipFill><a:blip r:embed=\"rId2\">%1</a:blip><a:stretch><a:fillRect/></a:stretch></a:blipFill><a:effectLst/></p:bgPr></p:bg>").arg(duotone).toUtf8());
        p.data["/ppt/slides/slide1.xml"].xml.replace("<a:blip r:embed=\"rId2\"/>", QStringLiteral("<a:blip r:embed=\"rId2\"><a:tint hue=\"10800000\" amt=\"100000\"/></a:blip>").toUtf8());
        auto d = deck::importPresentation(pack(p), &err);
        QVERIFY2(d, qPrintable(err));
        QStringList skipped;
        const QByteArray odp = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(odp, zip, &err));
        // The pictures the package holds: the background's after the duotone (97 of 255 in gray, between the two colors), and the picture's
        // (as a picture of what it looks like) after the tint, which turns every color to cyan: a picture with a change the other suite
        // can't say is a picture of itself, as one with a transparent color is.
        bool duotoned = false, tinted = false;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) {
            if (!it.key().startsWith(QStringLiteral("Pictures/"))) continue;
            QImage img;
            if (!img.loadFromData(it.value())) continue;
            const QColor c = img.pixelColor(img.width() / 2, img.height() / 2);
            if (it.key().startsWith(QStringLiteral("Pictures/object"))) tinted = tinted || (c.red() < 20 && c.blue() > 150 && c.green() > 150);
            else duotoned = duotoned || colorsNear(c, QColor(97, 97, 79), 2);
        }
        QVERIFY2(duotoned, "the background is the picture the duotone makes");
        QVERIFY2(tinted, "the picture is the picture the tint makes");
        // The same deck with no effects writes the picture it has, as it is.
        Parts plain = samplePptx();
        auto asIs = deck::importPresentation(pack(plain), &err);
        QVERIFY2(asIs, qPrintable(err));
        QMap<QString, QByteArray> plainZip;
        QVERIFY(readZip(deck::exportOdp(*asIs, false, &err), plainZip, &err));
        bool kept = false;
        for (auto it = plainZip.cbegin(); it != plainZip.cend(); ++it) kept = kept || (it.key().startsWith(QStringLiteral("Pictures/image")) && it.value() == tinyPng());
        QVERIFY(kept);
    }

    // The documents of the other suite are drawn as a presentation's are (brightness and contrast as the presentation program has them), so a
    // deck looks the same after it is saved as an .odp and opened again, and after it goes on to a .pptx.
    void odpImportDrawsPicturesAsAPresentationDoes()
    {
        QString err;
        auto d = deckWithPictureBlip(QStringLiteral("<a:blip r:embed=\"rId2\"><a:lum bright=\"21000\" contrast=\"52000\"/></a:blip>"), &err);
        QVERIFY2(d, qPrintable(err));
        const QColor first = colorOfSamplePicture(*d);
        QVERIFY2(colorsNear(first, QColor(255, 82, 0)), qPrintable(first.name()));
        const QByteArray odp = deck::exportOdp(*d, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        auto again = deck::importOdp(odp, &err);
        QVERIFY2(again, qPrintable(err));
        QVERIFY(again->slidePictures);
        QVERIFY2(colorsNear(colorOfSamplePicture(*again), first, 2), qPrintable(colorOfSamplePicture(*again).name()));
        // And through a .pptx after it.
        auto third = deck::importPresentation(deck::exportPresentation(*again, &err), &err);
        QVERIFY2(third, qPrintable(err));
        QVERIFY2(colorsNear(colorOfSamplePicture(*third), first, 2), qPrintable(colorOfSamplePicture(*third).name()));
    }

    // An object's name and its hidden mark are kept in the file, and a hidden object stays in it (it was left out when the file was opened).
    void odpKeepsObjectNamesAndHiddenMarks()
    {
        auto d = deck::newPresentation();
        auto shape = [&](const QString &name, double x, bool hidden) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->name = name;
            s->hidden = hidden;
            s->rect = QRectF(x, 200, 80, 60);
            s->fill = jp::Fill::solid(jp::ColorRef::rgb(QColor(0x20, 0x40, 0x80)));
            d->pages[0]->items.push_back(s);
        };
        shape(QStringLiteral("Seen box"), 20, false);
        shape(QStringLiteral("Secret <box> & more"), 140, true);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const jp::Item *seen = nullptr, *secret = nullptr;
        for (const jp::ItemPtr &it : back->pages[0]->items) {
            if (it->name == QLatin1String("Seen box")) seen = it.get();
            if (it->name == QLatin1String("Secret <box> & more")) secret = it.get();
        }
        QVERIFY(seen);
        QVERIFY(secret);
        QVERIFY(!seen->hidden);
        QVERIFY(secret->hidden);
        // (Saved again, the same.)
        auto third = deck::importOdp(deck::exportOdp(*back, false, &err), &err);
        QVERIFY2(third, qPrintable(err));
        int hiddenCount = 0;
        for (const jp::ItemPtr &it : third->pages[0]->items) hiddenCount += it->hidden;
        QCOMPARE(hiddenCount, 1);
    }

    // A hidden group and a hidden text frame are kept hidden through a save and open, and their parts are not hidden.
    void odpKeepsHiddenGroupsAndFrames()
    {
        auto d = deck::newPresentation();
        d->pages[0]->items.clear();
        auto shape = [&](const QString &name, double x) {
            auto s = std::make_shared<jp::ShapeItem>();
            s->name = name;
            s->rect = QRectF(x, 100, 60, 40);
            s->fill = jp::Fill::solid(jp::ColorRef::rgb(QColor(0x20, 0x40, 0x80)));
            return s;
        };
        auto group = std::make_shared<jp::GroupItem>();
        group->name = QStringLiteral("Hidden group");
        group->hidden = true;
        group->children = {shape(QStringLiteral("Part one"), 20), shape(QStringLiteral("Part two"), 100)};
        group->syncRect();
        d->pages[0]->items.push_back(group);
        auto frame = std::make_shared<jp::TextItem>();
        frame->name = QStringLiteral("Hidden frame");
        frame->hidden = true;
        frame->rect = QRectF(20, 300, 200, 60);
        frame->storyId = d->createStory();
        d->storyDoc(frame->storyId)->setPlainText(QStringLiteral("Words"));
        d->pages[0]->items.push_back(frame);
        d->pages[0]->items.push_back(shape(QStringLiteral("Plain"), 300));
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const jp::GroupItem *g = nullptr;
        const jp::Item *f = nullptr, *plain = nullptr;
        for (const jp::ItemPtr &it : back->pages[0]->items) {
            if (it->name == QLatin1String("Hidden group")) g = static_cast<const jp::GroupItem *>(it.get());
            if (it->name == QLatin1String("Hidden frame")) f = it.get();
            if (it->name == QLatin1String("Plain")) plain = it.get();
        }
        QVERIFY(g && f && plain);
        QVERIFY(g->hidden);
        QVERIFY(f->hidden);
        QVERIFY(!plain->hidden);
        QCOMPARE(int(g->children.size()), 2);
        for (const jp::ItemPtr &c : g->children) QVERIFY(!c->hidden);
    }

    // What an .odp can't hold is said before anything is written (the writer's own list), with the choice of a .pptx beside it; a presentation that loses nothing is saved without a word.
    void aLossyOdpSaveShowsTheListAndEachChoiceDoesWhatItSays()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        deck::addSection(*w.editor()->doc(), 0, QStringLiteral("Opening"));
        int asked = 0;
        QStringList seenLost;
        QString seenOwn;
        jp::LossyChoice answer = jp::LossyChoice::SaveAnyway;
        bool tick = false;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *dontAsk) {
            ++asked;
            seenLost = a.lost;
            seenOwn = a.ownFormat;
            *dontAsk = tick;
            return answer;
        });
        const QString odp = dir.filePath(QStringLiteral("talk.odp")), pptx = dir.filePath(QStringLiteral("talk.pptx"));
        // Save anyway: the list was shown, and the .odp is written.
        QVERIFY(w.saveTo(odp));
        QCOMPARE(asked, 1);
        QVERIFY2(seenLost.join(QLatin1Char('\n')).contains(QStringLiteral("Sections")), qPrintable(seenLost.join(QLatin1Char('\n'))));
        QCOMPARE(seenOwn, QStringLiteral(".pptx"));
        const QByteArray odpBytes = fileBytes(odp);
        QVERIFY(!odpBytes.isEmpty());
        // Cancel: nothing is written, and the presentation is still unsaved.
        w.editor()->change(QStringLiteral("Add"), [&] { deck::addSlide(*w.editor()->doc(), *deck::layoutOfType(*w.editor()->doc(), QStringLiteral("blank"))); });
        QVERIFY(w.editor()->isModified());
        answer = jp::LossyChoice::Cancel;
        QVERIFY(!w.saveTo(odp));
        QCOMPARE(fileBytes(odp), odpBytes);
        QVERIFY(w.editor()->isModified());
        QCOMPARE(w.editor()->filePath(), odp);
        // Save as the own format: a .pptx beside it, the window is now that file and saved, and the .odp is as it was.
        answer = jp::LossyChoice::SaveOwnFormat;
        QVERIFY(w.saveTo(odp));
        QVERIFY(QFileInfo::exists(pptx));
        QCOMPARE(fileBytes(odp), odpBytes);
        QCOMPARE(w.editor()->filePath(), pptx);
        QVERIFY(!w.editor()->isModified());
        QVERIFY2(w.windowTitle().startsWith(QStringLiteral("talk - ")), qPrintable(w.windowTitle()));   // (the name, without its ending)
        // A .pptx shows nothing.
        asked = 0;
        QVERIFY(w.saveTo(pptx));
        QCOMPARE(asked, 0);
        // Don't ask again: written, and the next save of that file is not asked, by its name through a link too.
        answer = jp::LossyChoice::SaveAnyway;
        tick = true;
        QVERIFY(w.saveTo(odp));
        QCOMPARE(asked, 1);
        QVERIFY(w.saveTo(odp));
        QCOMPARE(asked, 1);
        // Nothing lost: nothing is shown; a change that loses something is seen at the next save (what was found is not kept past a change).
        jp::lossyForgetAll();
        DeckWindow plain;
        asked = 0;
        const QString plainPath = dir.filePath(QStringLiteral("plain.odp"));
        QVERIFY(plain.saveTo(plainPath));
        QVERIFY(plain.saveTo(plainPath));
        QCOMPARE(asked, 0);
        plain.editor()->change(QStringLiteral("Add"), [&] { deck::addSection(*plain.editor()->doc(), 0, QStringLiteral("New")); });
        QVERIFY(plain.saveTo(plainPath));
        QCOMPARE(asked, 1);
        // A template of that kind offers a .potx.
        jp::lossyForgetAll();
        answer = jp::LossyChoice::SaveOwnFormat;
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("design.otp"))));
        QCOMPARE(seenOwn, QStringLiteral(".potx"));
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("design.potx"))));
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("design.otp"))));
        // (a picture of the real box, when asked for with JO_LOSSY_SHOT: the folder to put it in)
        if (!qEnvironmentVariableIsEmpty("JO_LOSSY_SHOT")) {
            jp::setLossyStandIn(nullptr);
            jp::lossyForgetAll();
            QTimer finder;
            QObject::connect(&finder, &QTimer::timeout, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!box) return;
                box->grab().save(qEnvironmentVariable("JO_LOSSY_SHOT") + QStringLiteral("/deck.png"));
                for (QAbstractButton *b : box->buttons())
                    if (box->buttonRole(b) == QMessageBox::RejectRole) b->click();
            });
            finder.start(20);
            QVERIFY(!w.saveTo(odp));
        }
        // Check Compatibility lists the same without saving.
        jp::setLossyStandIn([&](const jp::LossyAsk &, bool *) {
            ++asked;
            return jp::LossyChoice::Cancel;
        });
        asked = 0;
        QStringList told;
        w.setNotifier([&](const QString &, const QString &text) { told << text; });
        w.checkCompatibility();
        QVERIFY(!told.isEmpty() && told.last().contains(QStringLiteral("Sections")));
        QCOMPARE(asked, 0);
    }

    // A window with a notifier and no stand-in (as a test has) is never stopped by the box: the save goes on.
    void aLossyOdpSaveWithNoStandInAndANotifierAsksNothing()
    {
        jp::lossyForgetAll();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        deck::addSection(*w.editor()->doc(), 0, QStringLiteral("Opening"));
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("talk.odp"))));
        QVERIFY(QFileInfo::exists(dir.filePath(QStringLiteral("talk.odp"))));
    }

    // The final mark, which an .odp can't hold, is in the one list, not a message of its own; and the file is saved without it.
    void theFinalMarkIsInTheOdpList()
    {
        jp::lossyForgetAll();
        const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.editor()->doc()->props.custom = office::withMarkAsFinal(w.editor()->doc()->props.custom, true);
        QStringList seen;
        jp::setLossyStandIn([&](const jp::LossyAsk &a, bool *) {
            seen = a.lost;
            return jp::LossyChoice::SaveAnyway;
        });
        QVERIFY(w.saveTo(dir.filePath(QStringLiteral("final.odp"))));
        QVERIFY2(seen.join(QLatin1Char(' ')).contains(QStringLiteral("final")), qPrintable(seen.join(QLatin1Char(' '))));
    }

    // The notes page's places and the handout master are in the file (the master page's notes, and style:handout-master) and come back; a presentation with none writes none.
    void notesAndHandoutMasterLayoutsAreKeptInOpenDocumentFiles()
    {
        auto d = deck::newPresentation();
        const QSizeF page = deck::localePaper();
        QString err;
        {
            QStringList skipped;
            QMap<QString, QByteArray> plain;
            QVERIFY2(readZip(deck::exportOdp(*d, false, &err, &skipped), plain, &err), qPrintable(err));
            QVERIFY(!plain.value(QStringLiteral("styles.xml")).contains("style:handout-master"));
            auto plainBack = deck::importOdp(deck::exportOdp(*d, false, &err), &err);
            QVERIFY2(plainBack, qPrintable(err));
            QVERIFY(!deck::hasNotesMaster(*plainBack) && !deck::hasHandoutMaster(*plainBack) && !deck::hasHandoutPerPage(*plainBack));
        }
        deck::NotesMaster nm = deck::notesMasterOf(*d, page);
        nm.custom = true;
        nm.slideImage = QRectF(0.08, 0.12, 0.6, 0.3);
        nm.body = QRectF(0.08, 0.55, 0.84, 0.35);
        nm.header = QRectF(0.0, 0.0, 0.4, 0.05);
        nm.date = QRectF(0.55, 0.0, 0.4, 0.05);
        nm.footer = QRectF(0.0, 0.94, 0.4, 0.05);
        nm.number = QRectF(0.55, 0.94, 0.4, 0.05);
        nm.background = QColor(0xDD, 0xEE, 0xFF);
        deck::setNotesMaster(*d, nm);
        deck::HandoutMaster hm = deck::handoutMasterOf(*d, page);
        hm.custom = true;
        hm.landscape = true;
        hm.perPage = 6;
        hm.area = deck::defaultHandoutMaster(page.transposed()).area;
        hm.header = QRectF(0.03, 0.03, 0.4, 0.05);
        hm.background = QColor(0xFF, 0xEE, 0xDD);
        deck::setHandoutMaster(*d, hm);
        const QByteArray odp = deck::exportOdp(*d, false, &err);
        QVERIFY2(!odp.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> files;
        QVERIFY2(readZip(odp, files, &err), qPrintable(err));
        const QByteArray styles = files.value(QStringLiteral("styles.xml"));
        QVERIFY(styles.count("<draw:page-thumbnail") >= 7);
        QVERIFY(styles.contains("style:handout-master"));
        auto back = deck::importOdp(odp, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::hasNotesMaster(*back));
        QVERIFY(deck::hasHandoutMaster(*back));
        const deck::NotesMaster nb = deck::notesMasterOf(*back, page);
        // (the notes page of the file is its own size: the places are fractions of it)
        for (deck::NotesPart part : {deck::NotesPart::Body, deck::NotesPart::Header, deck::NotesPart::Date, deck::NotesPart::Footer, deck::NotesPart::Number})
            QVERIFY2(deck::nearly(nb.part(part), nm.part(part), 0.004), qPrintable(QString::number(int(part))));
        QCOMPARE(nb.background, nm.background);
        const deck::HandoutMaster hb = deck::handoutMasterOf(*back, page);
        QVERIFY(hb.landscape && hb.perPage == 6);
        QCOMPARE(hb.background, hm.background);
        QVERIFY(deck::nearly(hb.header, hm.header, 0.004));
        QVERIFY2(deck::nearly(hb.area, hm.area, 0.004), qPrintable(QStringLiteral("%1,%2 %3x%4").arg(hb.area.x()).arg(hb.area.y()).arg(hb.area.width()).arg(hb.area.height())));
        // Three to a page: the area is found from the slides beside their lines.
        for (int n : {1, 2, 3, 4, 9}) {
            hm.perPage = n;
            deck::setHandoutMaster(*d, hm);
            auto again = deck::importOdp(deck::exportOdp(*d, false, &err), &err);
            QVERIFY2(again, qPrintable(err));
            QCOMPARE(deck::handoutMasterOf(*again, page).perPage, n);
            QVERIFY2(deck::nearly(deck::handoutMasterOf(*again, page).area, hm.area, 0.004), qPrintable(QString::number(n)));
        }
    }

    // Speaker notes with bold, italic, a bulleted list, and a link are written to an open-document file and read back as the same story, and a second save of what was
    // read is the same bytes.
    void formattedNotesSurviveAnOpenDocumentFile()
    {
        auto d = deck::newPresentation();
        QTextDocument *story = d->storyDoc(d->pages[0]->notesStoryId);
        story->clear();
        QTextCursor c(story);
        QTextCharFormat bold, italic, link, plain;
        bold.setFontWeight(QFont::Bold);
        italic.setFontItalic(true);
        link.setAnchor(true);
        link.setAnchorHref(QStringLiteral("https://example.com/talk"));
        c.insertText(QStringLiteral("Bold"), bold);
        c.insertText(QStringLiteral(" "), plain);
        c.insertText(QStringLiteral("italic"), italic);
        c.insertText(QStringLiteral(" "), plain);
        c.insertText(QStringLiteral("link"), link);
        c.insertBlock();
        c.insertText(QStringLiteral("First point"), plain);
        c.createList(QTextListFormat::ListDisc);
        c.insertBlock();
        c.insertText(QStringLiteral("Second point"), plain);
        const QString words = QStringLiteral("Bold italic link\nFirst point\nSecond point");
        QCOMPARE(deck::notesText(*d, *d->pages[0]), words);
        auto kinds = [](const Document &doc) {
            const QTextDocument *sd = doc.storyDoc(doc.pages[0]->notesStoryId);
            QStringList out;
            for (QTextBlock b = sd->begin(); b.isValid(); b = b.next()) {
                out << QStringLiteral("block|%1").arg(b.textList() ? int(b.textList()->format().style()) : 0);
                for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                    const QTextCharFormat cf = it.fragment().charFormat();
                    out << QStringLiteral("%1|%2|%3|%4").arg(it.fragment().text()).arg(cf.fontWeight() > QFont::Normal).arg(cf.fontItalic()).arg(cf.isAnchor() ? cf.anchorHref() : QString());
                }
            }
            return out;
        };
        QString err;
        const QByteArray first = deck::exportOdp(*d, false, &err);
        QVERIFY2(!first.isEmpty(), qPrintable(err));
        auto back = deck::importOdp(first, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(deck::notesText(*back, *back->pages[0]), words);
        const QStringList read = kinds(*back);
        QVERIFY(read.contains(QStringLiteral("Bold|1|0|")));
        QVERIFY(read.contains(QStringLiteral("italic|0|1|")));
        QVERIFY(read.contains(QStringLiteral("link|0|0|https://example.com/talk")));
        QCOMPARE(read.filter(QStringLiteral("block|%1").arg(int(QTextListFormat::ListDisc))).size(), 2);
        const QByteArray second = deck::exportOdp(*back, false, &err);
        auto again = deck::importOdp(second, &err);
        QVERIFY2(again, qPrintable(err));
        QCOMPARE(kinds(*again), read);
        QCOMPARE(jp::storyToJson(again->storyDoc(again->pages[0]->notesStoryId)), jp::storyToJson(back->storyDoc(back->pages[0]->notesStoryId)));
        QMap<QString, QByteArray> a, b;
        QVERIFY2(readZip(second, a, &err), qPrintable(err));
        QVERIFY2(readZip(deck::exportOdp(*again, false, &err), b, &err), qPrintable(err));
        QCOMPARE(b.value(QStringLiteral("content.xml")), a.value(QStringLiteral("content.xml")));
    }

    // A handout master with more thumbnails than any page holds, and places that are not numbers, is read within limits.
    void hostileHandoutMastersInOpenDocumentFilesAreBounded()
    {
        auto d = deck::newPresentation();
        deck::HandoutMaster hm = deck::handoutMasterOf(*d, deck::localePaper());
        hm.custom = true;
        hm.perPage = 4;
        deck::setHandoutMaster(*d, hm);
        QString err;
        QMap<QString, QByteArray> files;
        QVERIFY2(readZip(deck::exportOdp(*d, false, &err), files, &err), qPrintable(err));
        QString styles = QString::fromUtf8(files.value(QStringLiteral("styles.xml")));
        QString crowd;
        for (int i = 0; i < 100000; ++i) crowd += QStringLiteral("<draw:page-thumbnail svg:x=\"1cm\" svg:y=\"1cm\" svg:width=\"1cm\" svg:height=\"1cm\" presentation:class=\"page\"/>");
        const int at = styles.indexOf(QLatin1String("</style:handout-master>"));
        QVERIFY(at > 0);
        styles.insert(at, crowd);
        styles.replace(QRegularExpression(QStringLiteral("svg:x=\"[0-9.]+cm\" svg:y=\"[0-9.]+cm\" svg:width=\"[0-9.]+cm\" svg:height=\"[0-9.]+cm\" presentation:class=\"header\"")),
                       QStringLiteral("svg:x=\"1e400cm\" svg:y=\"-5cm\" svg:width=\"nancm\" svg:height=\"0cm\" presentation:class=\"header\""));
        ZipWriter zip;
        for (auto it = files.cbegin(); it != files.cend(); ++it) zip.add(it.key(), it.key() == QLatin1String("styles.xml") ? styles.toUtf8() : it.value(), true);
        QElapsedTimer timer;
        timer.start();
        auto read = deck::importOdp(zip.finish(), &err);
        QVERIFY2(read, qPrintable(err));
        QVERIFY(timer.elapsed() < 20000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")));
        const deck::HandoutMaster back = deck::handoutMasterOf(*read, deck::localePaper());
        QVERIFY(deck::isHandoutCount(back.perPage));
        QVERIFY(back.header.left() >= 0 && back.header.right() <= 1.0000001 && back.header.width() >= 0.0049);
    }

    // A presentation written as an open document is valid against the standard's schema (third_party/odf_schema; tests/office/odfvalidate.cpp loads the machine's libxml2, and a machine
    // without it skips this and says why): content.xml, styles.xml, settings.xml when there is one, and the manifest. It says it is version 1.3, which the schema here (1.2) cannot check, so the version is read as 1.2 and what 1.3 added would show as errors; the names of the other suite's extension namespaces are taken out and listed apart.
    // The text styles of the notes master are not in an .odp file, and the person is told.
    void theNotesMasterTextStylesAreNamedAsLeftOutOfAnOdpFile()
    {
        auto d = deck::newPresentation();
        QString err;
        QStringList skipped;
        QVERIFY(!deck::exportOdp(*d, false, &err, &skipped).isEmpty());
        QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('|'))));
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        deck::NotesLevel level;
        level.size = 18;
        m.levels = {level};
        deck::setNotesMaster(*d, m);
        QVERIFY(!deck::exportOdp(*d, false, &err, &skipped).isEmpty());
        QVERIFY2(skipped.contains(QStringLiteral("The text styles of the notes master can't be saved in this kind of file.")), qPrintable(skipped.join(QLatin1Char('|'))));
    }

    // A level's bullet (a symbol font's character too) is one of those text styles: the person is told, and the file reads back with none of it, not a half.
    void aNotesMasterSymbolBulletIsNamedAsLeftOutOfAnOdpFile()
    {
        auto d = deck::newPresentation();
        deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
        deck::NotesLevel level;
        level.bullet = QString(QChar(0x00FC));
        level.bulletFont = QStringLiteral("Wingdings");
        m.levels = {level};
        deck::setNotesMaster(*d, m);
        QString err;
        QStringList skipped;
        const QByteArray file = deck::exportOdp(*d, false, &err, &skipped);
        QVERIFY2(!file.isEmpty(), qPrintable(err));
        QVERIFY2(skipped.contains(QStringLiteral("The text styles of the notes master can't be saved in this kind of file.")), qPrintable(skipped.join(QLatin1Char('|'))));
        auto back = deck::importOdp(file, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(deck::notesMasterOf(*back, QSizeF(540, 720)).levels.isEmpty());
    }

    // The line round the slide's picture on the notes master, off and on, is saved in an .odp file and read again.
    void theNotesMastersSlideImageFrameIsSavedInAnOdpFileInBothStates()
    {
        for (const bool frame : {false, true}) {
            auto d = deck::newPresentation();
            deck::NotesMaster m = deck::notesMasterOf(*d, QSizeF(540, 720));
            m.custom = true;
            m.frame = frame;
            deck::setNotesMaster(*d, m);
            QString err;
            QStringList skipped;
            const QByteArray file = deck::exportOdp(*d, false, &err, &skipped);
            QVERIFY2(!file.isEmpty(), qPrintable(err));
            QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QLatin1Char('|'))));
            auto back = deck::importOdp(file, &err);
            QVERIFY2(back, qPrintable(err));
            QCOMPARE(deck::notesMasterOf(*back, QSizeF(540, 720)).frame, frame);
            // and once more from what was read
            auto third = deck::importOdp(deck::exportOdp(*back, false, &err), &err);
            QVERIFY2(third, qPrintable(err));
            QCOMPARE(deck::notesMasterOf(*third, QSizeF(540, 720)).frame, frame);
        }
    }

    void aPlainPresentationIsValidAgainstTheSchema()
    {
        auto d = lettered(3);
        QString err;
        const QByteArray bytes = deck::exportOdp(*d, false, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(bytes, parts));
        QStringList wanted{QStringLiteral("content.xml"), QStringLiteral("styles.xml"), QStringLiteral("META-INF/manifest.xml")};
        if (parts.contains(QStringLiteral("settings.xml"))) wanted << QStringLiteral("settings.xml");
        if (parts.contains(QStringLiteral("meta.xml"))) wanted << QStringLiteral("meta.xml");
        // the shortcut, stated: the writer's own version is 1.3 (asserted here), the schema is 1.2's, so the check reads 1.3 as 1.2
        for (const QString &name : {QStringLiteral("content.xml"), QStringLiteral("styles.xml")}) {
            const QByteArray head = parts.value(name).left(3000);
            QVERIFY2(head.contains("office:version=\"1.3\""), qPrintable(name + QLatin1String(" is not written as version 1.3: the check below reads 1.3 as 1.2 (the schema here is 1.2's), so it must be changed with the writer's version")));
        }
        QVERIFY2(parts.value(QStringLiteral("META-INF/manifest.xml")).contains("manifest:version=\"1.3\""), "the manifest is not written as version 1.3: the check reads 1.3 as 1.2 (the schema here is 1.2's)");
        const odfcheck::Result r = odfcheck::checkPackage(bytes, wanted, true);
        if (!r.ran) ODF_SKIP_OR_FAIL(r.skip);
        QCOMPARE(r.parts, int(wanted.size()));
        QCOMPARE(r.wrappers, 0);
        QVERIFY2(r.warnings.isEmpty(), qPrintable(r.warnings.mid(0, 3).join(QLatin1Char('\n'))));
        QVERIFY2(r.errors.isEmpty(), qPrintable(QString::number(r.errors.size()) + QLatin1String(" errors: ") + r.errors.mid(0, 6).join(QLatin1Char('\n'))));
        QVERIFY2(odfcheck::unlistedPrivateName(r).isEmpty(), qPrintable(QLatin1String("a name of another maker: ") + odfcheck::unlistedPrivateName(r)));
    }
    // A save as .odp is held to what its reader takes, for each limit of it: a presentation just under the limit says nothing and is read whole, one past it says what it leaves
    // out (once, with the number), and what is read again is exactly what the save kept, with nothing more said at opening. The limits are lowered for the test (OdpLimits).
    void anOdpSaveHoldsTheSlidesToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.slides = 3;
        for (const int slides : {3, 5}) {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < slides) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("slides.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QCOMPARE(int(r.back->pages.size()), 3);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("slides, so the slides after"));
            if (slides == 3) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("This kind of file keeps up to 3 slides, so the slides after slide 3 are left out.")});
        }
    }

    void anOdpSaveHoldsTheObjectsOfASlideToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.shapes = 12;   // (a master has some)
        for (const int extra : {0, 2}) {
            auto d = deck::newPresentation();
            while (int(d->pages.size()) < 2) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            for (int slide = 0; slide < 2; ++slide) {
                d->pages[slide]->items.clear();
                for (int i = 0; i < 12 + extra; ++i) {
                    auto sh = std::make_shared<ShapeItem>();
                    sh->rect = QRectF(10 + 5 * i, 10 + 5 * i, 30, 20);
                    d->pages[slide]->items.push_back(sh);
                }
            }
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("objects.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QCOMPARE(int(r.back->pages[0]->items.size()), 12);
            QCOMPARE(int(r.back->pages[1]->items.size()), 12);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("more objects than"));
            if (extra == 0) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("Some slides hold more objects than this kind of file keeps (12 on a slide). Objects left out: 4.")});
        }
    }

    void anOdpSaveHoldsTheRowsAndColumnsOfATableToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.tableSide = 3;
        for (const int side : {3, 5}) {
            auto d = deck::newPresentation();
            d->pages[0]->items.clear();
            d->pages[0]->items.push_back(tableOf(*d, side, side + 1, QStringLiteral("x")));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("side.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const TableItem *t = firstTableOn(*r.back->pages[0]);
            QVERIFY(t);
            QCOMPARE(t->rows, 3);
            QCOMPARE(t->cols, 3);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("Some tables are larger"));
            if (side == 3) QCOMPARE(said.size(), 1);   // (it has a column too many)
            else QCOMPARE(said, QStringList{QStringLiteral("Some tables are larger than this kind of file keeps (3 rows or columns, and 10,000 cells). Tables saved smaller: 1.")});
        }
    }

    void anOdpSaveHoldsTheCellsOfATableToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.tableCells = 12;
        for (const int rows : {3, 5}) {
            auto d = deck::newPresentation();
            d->pages[0]->items.clear();
            d->pages[0]->items.push_back(tableOf(*d, rows, 4, QStringLiteral("x")));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("cells.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const TableItem *t = firstTableOn(*r.back->pages[0]);
            QVERIFY(t);
            QCOMPARE(t->rows, 3);
            QCOMPARE(t->cols, 4);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("Some tables are larger"));
            if (rows == 3) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said.size(), 1);
        }
    }

    void anOdpSaveHoldsTheLettersOfATableToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.tableChars = 6;
        for (const int rows : {1, 2}) {
            auto d = deck::newPresentation();
            d->pages[0]->items.clear();
            d->pages[0]->items.push_back(tableOf(*d, rows, 2, QStringLiteral("abc")));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("chars.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const TableItem *t = firstTableOn(*r.back->pages[0]);
            QVERIFY(t);
            QCOMPARE(t->rows, rows);
            QCOMPARE(r.back->storyDoc(t->cell(0, 1).storyId)->toPlainText(), QStringLiteral("abc"));
            if (rows == 2) QVERIFY(r.back->storyDoc(t->cell(1, 0).storyId)->toPlainText().isEmpty());
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("Some tables hold more text"));
            if (rows == 1) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("Some tables hold more text than this kind of file keeps (6 letters in a table). Tables saved without the text of their last cells: 1.")});
        }
    }

    void anOdpSaveHoldsTheParagraphsOfATextToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.paragraphs = 40;   // (the masters have a few of them)
        for (const int paragraphs : {40, 43}) {
            auto d = deck::newPresentation();
            d->pages[0]->items.clear();
            QStringList lines;
            for (int i = 0; i < paragraphs; ++i) lines << QStringLiteral("p%1").arg(i);
            d->pages[0]->items.push_back(textBoxOf(*d, lines.join(QLatin1Char('\n'))));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("paragraphs.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const QStringList back = textBoxesOf(*r.back, *r.back->pages[0]);
            QCOMPARE(int(back.size()), 1);
            QCOMPARE(back[0].count(QLatin1Char('\n')) + 1, 40);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            QCOMPARE(int(linesWith(r.saved, QStringLiteral("Some text holds more")).size()), paragraphs == 40 ? 0 : 1);
        }
    }

    void anOdpSaveHoldsTheLettersOfATextToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.letters = 60;   // (the masters have up to 37 in a place)
        for (const int letters : {60, 75}) {
            auto d = deck::newPresentation();
            d->pages[0]->items.clear();
            d->pages[0]->items.push_back(textBoxOf(*d, QString(30, QLatin1Char('a')) + QLatin1Char('\n') + QString(letters - 30, QLatin1Char('b'))));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("letters.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const QStringList back = textBoxesOf(*r.back, *r.back->pages[0]);
            QCOMPARE(int(back.size()), 1);
            QCOMPARE(back[0], QString(30, QLatin1Char('a')) + QLatin1Char('\n') + QString(30, QLatin1Char('b')));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            QCOMPARE(int(linesWith(r.saved, QStringLiteral("Some text holds more")).size()), letters == 60 ? 0 : 1);
        }
    }

    void anOdpSaveHoldsTheEffectsOfASlideToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.effects = 3;
        for (const int effects : {3, 5}) {
            auto d = deck::newPresentation();
            Page &slide = *d->pages[0];
            slide.items.clear();
            auto sh = std::make_shared<ShapeItem>();
            sh->rect = QRectF(20, 40, 60, 40);
            slide.items.push_back(sh);
            deck::AnimSequence seq;
            for (int i = 0; i < effects; ++i) {
                deck::Anim an = deck::makeAnim(QStringLiteral("entr.dissolve"), deck::shapeNumber(slide, sh->id));
                an.variant = QStringLiteral("none");
                seq.add(an);
            }
            deck::setAnimations(*d, slide, seq);
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("effects.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QCOMPARE(int(deck::readAnimations(*r.back->pages[0], r.back.get()).effects.size()), 3);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("more animation effects than"));
            if (effects == 3) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("Some slides hold more animation effects than this kind of file keeps (3 on a slide). Effects left out: 2.")});
        }
    }

    // A text with exactly the most letters keeps a paragraph after it that has none, as the reader takes it; one with letters in it loses them, and the save says so once.
    void anOdpSaveKeepsTheParagraphsAfterTheLastLetterItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.letters = 60;
        const QString full(60, QLatin1Char('a'));
        for (const QString &after : {QString(), QStringLiteral("b")}) {
            auto d = deck::newPresentation();
            d->pages[0]->items.clear();
            d->pages[0]->items.push_back(textBoxOf(*d, full + QLatin1Char('\n') + after));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("after.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const QStringList back = textBoxesOf(*r.back, *r.back->pages[0]);
            QCOMPARE(int(back.size()), 1);
            QCOMPARE(back[0], full + QLatin1Char('\n'));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            QCOMPARE(int(linesWith(r.saved, QStringLiteral("Some text holds more")).size()), after.isEmpty() ? 0 : 1);
        }
    }

    // Links to slides that a cut left out are left out of the save, as a .pptx save does it, and the custom shows and sections that name them are told.
    void anOdpSaveTellsOfLinksShowsAndSectionsOfSlidesItLeavesOut()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.slides = 3;
        auto d = deck::newPresentation();
        while (int(d->pages.size()) < 5) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        d->pages[0]->items.clear();
        auto kept = std::make_shared<ShapeItem>();
        kept->rect = QRectF(10, 10, 30, 20);
        kept->hyperlink = office::slideLink(2);
        auto gone = std::make_shared<ShapeItem>();
        gone->rect = QRectF(50, 10, 30, 20);
        gone->hyperlink = office::slideLink(5);
        auto words = textBoxOf(*d, QStringLiteral("see slide four"));
        {
            QTextCursor c(d->storyDoc(words->storyId));
            c.select(QTextCursor::Document);
            QTextCharFormat cf;
            cf.setAnchor(true);
            cf.setAnchorHref(office::slideLink(4));
            c.mergeCharFormat(cf);
        }
        d->pages[0]->items = {kept, gone, words};
        deck::setCustomShows(*d, {{1, QStringLiteral("Some"), {d->pages[0]->id, d->pages[4]->id}}, {2, QStringLiteral("Late"), {d->pages[3]->id, d->pages[4]->id}}});
        deck::setSections(*d, {{deck::newSectionId(), QStringLiteral("First"), 3}, {deck::newSectionId(), QStringLiteral("Second"), 2}});
        const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("links.odp")));
        QVERIFY2(r.back, qPrintable(r.error));
        QCOMPARE(int(r.back->pages.size()), 3);
        QCOMPARE(r.back->pages[0]->items[0]->hyperlink, office::slideLink(2));
        QVERIFY(r.back->pages[0]->items[1]->hyperlink.isEmpty());
        QCOMPARE(int(linesWith(r.saved, QStringLiteral("Links to a slide that is no longer in the presentation were left out (2).")).size()), 1);
        QCOMPARE(int(linesWith(r.saved, QStringLiteral("Custom shows left out, as all of their slides were left out: 1.")).size()), 1);
        QCOMPARE(int(linesWith(r.saved, QStringLiteral("Custom shows saved with fewer slides, as some of their slides were left out: 1.")).size()), 1);
        QCOMPARE(int(linesWith(r.saved, QStringLiteral("Sections saved with no slides, as all of their slides were left out: 1.")).size()), 1);
    }

    // A group counts for itself and each object in it, as the reader counts, and one that is kept whole or not at all; a group with nothing in it is not written, so it counts for none.
    void anOdpSaveCountsAGroupAndWhatItHoldsToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.shapes = 12;   // (a master has some)
        for (const int extra : {0, 1}) {
            auto d = deck::newPresentation();
            Page &slide = *d->pages[0];
            slide.items.clear();
            auto group = std::make_shared<GroupItem>();
            for (int i = 0; i < 3; ++i) {
                auto sh = std::make_shared<ShapeItem>();
                sh->rect = QRectF(10 + 40 * i, 10, 30, 20);
                group->children.push_back(sh);
            }
            group->syncRect();
            slide.items.push_back(group);
            slide.items.push_back(std::make_shared<GroupItem>());   // nothing in it: not written
            for (int i = 0; i < 8 + extra; ++i) {
                auto sh = std::make_shared<ShapeItem>();
                sh->rect = QRectF(10 + 5 * i, 100 + 5 * i, 30, 20);
                slide.items.push_back(sh);
            }
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("group.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QCOMPARE(int(r.back->pages[0]->items.size()), 9);
            QCOMPARE(int(static_cast<const GroupItem &>(*r.back->pages[0]->items[0]).children.size()), 3);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("more objects than"));
            if (extra == 0) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("Some slides hold more objects than this kind of file keeps (12 on a slide). Objects left out: 1.")});
        }
    }

    // Effects of the groups a click on an object starts count with the main ones. (A slide's effects are held to the same most when they are made, so past the limit is reachable in a
    // file only by a lowered limit or by these groups.)
    void anOdpSaveHoldsTheEffectsOfClickGroupsToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.effects = 4;
        for (const int inGroup : {2, 4}) {
            auto d = deck::newPresentation();
            Page &slide = *d->pages[0];
            slide.items.clear();
            auto sh = std::make_shared<ShapeItem>();
            sh->rect = QRectF(20, 40, 60, 40);
            slide.items.push_back(sh);
            const int number = deck::shapeNumber(slide, sh->id);
            deck::AnimSequence seq;
            deck::TriggerSeq trigger;
            trigger.shape = number;
            for (int i = 0; i < 2; ++i) {
                deck::Anim an = deck::makeAnim(QStringLiteral("entr.dissolve"), number);
                an.variant = QStringLiteral("none");
                seq.add(an);
            }
            for (int i = 0; i < inGroup; ++i) {
                deck::Anim an = deck::makeAnim(QStringLiteral("entr.dissolve"), number);
                an.variant = QStringLiteral("none");
                trigger.effects.push_back(an);
            }
            seq.triggers.push_back(trigger);
            deck::setAnimations(*d, slide, seq);
            QCOMPARE(effectCount(deck::readAnimations(slide, d.get())), 2 + inGroup);
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("click.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QCOMPARE(effectCount(deck::readAnimations(*r.back->pages[0], r.back.get())), 4);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("more animation effects than"));
            if (inGroup == 2) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("Some slides hold more animation effects than this kind of file keeps (4 on a slide). Effects left out: 2.")});
        }
    }

    // Master pages: a slide master is one, and so is a layout that has a page of its own. Past the limit the first of them are kept, and a slide that stood on one that is left out stands on one that is kept.
    void anOdpSaveHoldsTheMasterPagesToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.masters = 3;
        for (const int masters : {3, 5}) {
            auto d = deck::newPresentation();
            while (int(deck::layouts(*d).size()) < 9 * masters) QVERIFY(deck::addSlideMaster(*d));
            QVector<QString> ids;
            for (const auto &m : d->masters)
                if (deck::isSlideMaster(*m)) ids << m->id;
            QCOMPARE(int(ids.size()), masters);
            for (const QString &id : ids) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank"), id));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("masters.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            int kept = 0;
            for (const auto &m : r.back->masters) kept += deck::isSlideMaster(*m);
            QCOMPARE(kept, 3);
            QCOMPARE(int(r.back->pages.size()), int(d->pages.size()));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("master pages, and a layout"));
            if (masters == 3) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("This kind of file keeps up to 3 master pages, and a layout with a page of its own is one. Master pages and layouts left out: 2.")});
        }
    }

    void anOdpSaveCountsTheLayoutsWithAPageOfTheirOwnAmongTheMasterPages()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.masters = 3;
        for (const int own : {2, 4}) {
            auto d = deck::newPresentation();
            const QString base = d->masters.first()->id;
            for (int i = 0; i < own; ++i) {
                MasterPage *layout = deck::addLayout(*d, base);
                QVERIFY(layout);
                auto sh = std::make_shared<ShapeItem>();
                sh->rect = QRectF(10, 10 + 5 * i, 30, 20);
                layout->items.push_back(sh);
                deck::addSlide(*d, *layout);
            }
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("layoutpages.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            int kept = 0;
            for (const auto &m : r.back->masters) kept += deck::isSlideMaster(*m);
            QCOMPARE(kept, 3);
            QCOMPARE(int(r.back->pages.size()), int(d->pages.size()));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("master pages, and a layout"));
            if (own == 2) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("This kind of file keeps up to 3 master pages, and a layout with a page of its own is one. Master pages and layouts left out: 2.")});
        }
    }

    // The objects of a master page: no more of them than the reader takes of one, the placeholders kept before the other objects.
    void anOdpSaveHoldsTheObjectsOfAMasterPageToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.shapes = 9;
        for (const int extra : {0, 3}) {
            auto d = deck::newPresentation();
            MasterPage *master = d->masters.first().get();
            const int holders = int(master->items.size());
            while (int(master->items.size()) < 9 + extra) {
                auto sh = std::make_shared<ShapeItem>();
                sh->rect = QRectF(10 + 5 * int(master->items.size()), 10, 30, 20);
                master->items.push_back(sh);
            }
            QVERIFY(holders < 9);
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("masterobjects.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const MasterPage *back = nullptr;
            for (const auto &m : r.back->masters)
                if (deck::isSlideMaster(*m)) back = m.get();
            QVERIFY(back);
            QCOMPARE(int(back->items.size()), 9);
            int holdersBack = 0;
            for (const ItemPtr &it : back->items) holdersBack += it->role.startsWith(QLatin1String("ph:"));
            QCOMPARE(holdersBack, holders);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("master pages and layouts hold more objects"));
            if (extra == 0) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("Some master pages and layouts hold more objects than this kind of file keeps (9 on a page). Objects left out: 3.")});
        }
    }

    void anOdpSaveHoldsTheObjectsOfALayoutToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.shapes = 9;
        for (const int extra : {0, 3}) {
            auto d = deck::newPresentation();
            const int decor = int(d->masters.first()->items.size());
            MasterPage *layout = deck::addLayout(*d, d->masters.first()->id);
            QVERIFY(layout);
            const int own = int(layout->items.size());
            // (the master's own objects stand under the layout's: nine in all fit a page)
            int added = 0;
            while (decor + own - 5 + added < 9 + extra) {
                auto sh = std::make_shared<ShapeItem>();
                sh->rect = QRectF(10 + 5 * added, 10, 30, 20);
                layout->items.push_back(sh);
                ++added;
            }
            deck::addSlide(*d, *layout);
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("layoutobjects.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("master pages and layouts hold more objects"));
            if (extra == 0) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QVERIFY2(said.size() == 1, qPrintable(r.saved.join(QLatin1Char('|'))));
        }
    }

    // The notes of a slide are text like any other: past the paragraphs the reader takes of one, the save cuts them and says so.
    void anOdpSaveHoldsTheTextOfNotesToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.paragraphs = 8;   // (the prompts of a master have a few)
        for (const int paragraphs : {8, 11}) {
            auto d = deck::newPresentation();
            QStringList lines;
            for (int i = 0; i < paragraphs; ++i) lines << QStringLiteral("note %1").arg(i);
            QTextDocument *notes = d->storyDoc(d->pages[0]->notesStoryId);
            QVERIFY(notes);
            notes->setPlainText(lines.join(QLatin1Char('\n')));
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("notes.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            const QTextDocument *back = r.back->storyDoc(r.back->pages[0]->notesStoryId);
            QVERIFY(back);
            QCOMPARE(back->blockCount(), 8);
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QStringList said = linesWith(r.saved, QStringLiteral("Pieces of text cut short"));
            if (paragraphs == 8) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said.size(), 1);
        }
    }

    // The presentation the person goes on editing is the same after a save that left things out.
    void aHeldOdpSaveLeavesTheOpenPresentationAsItWas()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.slides = 2;
        lim.letters = 40;
        lim.paragraphs = 3;
        lim.shapes = 12;
        auto d = deck::newPresentation();
        while (int(d->pages.size()) < 4) deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
        d->pages[0]->items.clear();
        d->pages[0]->items.push_back(textBoxOf(*d, QString(50, QLatin1Char('a')) + QStringLiteral("\nb\nc\nd\ne")));
        auto link = std::make_shared<ShapeItem>();
        link->rect = QRectF(10, 100, 30, 20);
        link->hyperlink = office::slideLink(4);
        d->pages[0]->items.push_back(link);
        const QJsonObject before = d->snapshot().json;
        const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("whole.odp")));
        QVERIFY2(r.back, qPrintable(r.error));
        QVERIFY(!linesWith(r.saved, QStringLiteral("is no longer in the presentation")).isEmpty());
        QCOMPARE(int(d->pages.size()), 4);
        QVERIFY(d->snapshot().json == before);
    }

    // The sound files of clicks and effects: the reader keeps them up to a total (a file two actions share counts once); the save leaves out the last ones that would pass it, and says so.
    void anOdpSaveHoldsTheSoundsToTheTotalItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const int size = 64;
        for (const int sounds : {3, 4}) {
            auto d = deck::newPresentation();
            Page &slide = *d->pages[0];
            slide.items.clear();
            auto sh = std::make_shared<ShapeItem>();
            sh->rect = QRectF(20, 40, 60, 40);
            slide.items.push_back(sh);
            QStringList ids;
            for (int i = 0; i < sounds; ++i) ids << d->addMedia(soundFileOf(size, char('a' + i)), QStringLiteral("audio/wav"), QStringLiteral("wav"));
            sh->clickSoundMedia = ids[0];
            const int number = deck::shapeNumber(slide, sh->id);
            deck::AnimSequence seq;
            // (the click's sound again, then the others: three files in all, or four)
            for (const QString &id : QStringList{ids[1], ids[0]} + ids.mid(2)) {
                deck::Anim an = deck::makeAnim(QStringLiteral("entr.dissolve"), number);
                an.variant = QStringLiteral("none");
                an.sound = deck::SoundKind::File;
                an.soundMedia = id;
                seq.add(an);
            }
            deck::setAnimations(*d, slide, seq);
            SoundTotal total(3 * size);
            const OdpHeld r = saveHeldAndReopen(*d, deck::OdpLimits(), dir.filePath(QStringLiteral("sounds.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            QCOMPARE(int(r.back->media.size()), 3);
            QVERIFY(!r.back->pages[0]->items.empty() && !r.back->pages[0]->items[0]->clickSoundMedia.isEmpty());
            const deck::AnimSequence back = deck::readAnimations(*r.back->pages[0], r.back.get());
            QCOMPARE(int(back.effects.size()), sounds);
            int withSound = 0;
            for (const deck::Anim &a : back.effects) withSound += a.sound == deck::SoundKind::File && !a.soundMedia.isEmpty();
            QCOMPARE(withSound, 3);
            const QStringList said = linesWith(r.saved, QStringLiteral("a sound that an effect plays could not be read"));
            if (sounds == 3) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said.size(), 1);
        }
    }

    // The layouts the reader makes (one for each master page and set of placeholders its slides have): past its limit the save moves the slides past it to a layout the master page has.
    void anOdpSaveHoldsTheLayoutsToWhatItsReaderMakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.layouts = 4;
        const QVector<QStringList> sets = {{"title"}, {"title", "obj"}, {"title", "obj", "obj"}, {"obj"}, {"obj", "obj"}};
        for (const int kinds : {4, 5}) {
            auto d = deck::newPresentation();
            d->pages.clear();
            for (int i = 0; i < kinds; ++i) addHolderSlide(*d, sets[i]);
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("layouts.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            QCOMPARE(int(r.back->pages.size()), kinds);
            const QStringList said = linesWith(r.saved, QStringLiteral("more layouts than"));
            if (kinds == 4) {
                QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
                QCOMPARE(holdersOnPage(*r.back->pages[3]), 1);
            } else {
                QCOMPARE(said, QStringList{QStringLiteral("Some slides use more layouts than this kind of file keeps (4). Slides moved to a layout already in use on the same master page: 1.")});
                // (the slide with two content places takes the layout with one: its second is an object like any other)
                QCOMPARE(holdersOnPage(*r.back->pages[4]), 1);
                QCOMPARE(int(r.back->pages[4]->items.size()), 2);
            }
        }
    }

    // A slide on a master page or layout that is left out stands on, in this order: the layout of its kind on its own master page, that master page, the layout of its kind on the first master page kept, that master page.
    void anOdpSaveMovesSlidesOfLeftOutMastersToTheClosestOne()
    {
        PinnedLocale us;
        deck::OdpLimits lim;
        lim.masters = 3;
        auto d = deck::newPresentation();
        while (int(deck::layouts(*d).size()) < 9 * 5) QVERIFY(deck::addSlideMaster(*d));
        QVector<QString> ids;
        for (const auto &m : d->masters)
            if (deck::isSlideMaster(*m)) ids << m->id;
        QCOMPARE(int(ids.size()), 5);
        auto ownPage = [&](const QString &base, const QString &type) {
            MasterPage *layout = deck::addLayout(*d, base);
            layout->props[QStringLiteral("type")] = type;
            auto sh = std::make_shared<ShapeItem>();
            sh->rect = QRectF(10, 10, 30, 20);
            layout->items.push_back(sh);
            return layout;
        };
        d->pages.clear();
        auto slideOn = [&](const QString &masterId) {
            deck::addSlide(*d, *deck::layoutOfType(*d, QStringLiteral("blank")));
            d->pages.last()->masterId = masterId;
        };
        slideOn(deck::layoutOfType(*d, QStringLiteral("obj"), ids[4])->id);        // layout of a master page left out
        slideOn(deck::layoutOfType(*d, QStringLiteral("titleOnly"), ids[3])->id);  // another
        slideOn(ids[4]);                                                           // a master page left out
        slideOn(ownPage(ids[1], QStringLiteral("titleOnly"))->id);                 // own page left out: its kind is on its master page
        slideOn(ownPage(ids[2], QStringLiteral("cust"))->id);                      // own page left out, no other of its kind: its master page
        QStringList told;
        LowerLimits lowered(lim);
        const std::unique_ptr<Document> held = deck::holdToOdpReader(*d, &told);
        QVERIFY(held);
        QCOMPARE(held->pages[0]->masterId, deck::layoutOfType(*d, QStringLiteral("obj"), ids[0])->id);
        QCOMPARE(held->pages[1]->masterId, deck::layoutOfType(*d, QStringLiteral("titleOnly"), ids[0])->id);
        QCOMPARE(held->pages[2]->masterId, ids[0]);
        QCOMPARE(held->pages[3]->masterId, deck::layoutOfType(*d, QStringLiteral("titleOnly"), ids[1])->id);
        QCOMPARE(held->pages[4]->masterId, ids[2]);
        QVERIFY(held->master(held->pages[3]->masterId));
        const QStringList said = linesWith(told, QStringLiteral("were moved to another one"));
        QCOMPARE(said, QStringList{QStringLiteral("Some slides stood on a master page or layout that this kind of file can't keep, so they were moved to another one. Slides moved: 5.")});
    }

    // A layout whose base is not a slide master is written under the first one: the objects it gets from there count, so the page stays within the limit.
    void anOdpSaveCountsTheMasterObjectsUnderALayoutWithNoBase()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.shapes = 12;
        auto d = deck::newPresentation();
        MasterPage *master = d->masters.first().get();
        for (int i = 0; i < 4; ++i) {
            auto sh = std::make_shared<ShapeItem>();
            sh->rect = QRectF(10 + 5 * i, 10, 30, 20);
            master->items.push_back(sh);
        }
        MasterPage *layout = deck::addLayout(*d, master->id);
        QVERIFY(layout);
        layout->baseId = QStringLiteral("no-such-master");
        for (int i = 0; layout->items.size() < 11; ++i) {
            auto sh = std::make_shared<ShapeItem>();
            sh->rect = QRectF(10 + 5 * i, 50, 30, 20);
            layout->items.push_back(sh);
        }
        deck::addSlide(*d, *layout);
        const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("nobase.odp")));
        QVERIFY2(r.back, qPrintable(r.error));
        QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
        for (const auto &m : r.back->masters)
            if (deck::isSlideMaster(*m)) QVERIFY(m->items.size() <= 12);
        QCOMPARE(linesWith(r.saved, QStringLiteral("master pages and layouts hold more objects")).size(), 1);
    }

    // When the objects of a master page leave no room for the placeholders of a layout, the layout keeps its placeholders first, and as many of the master page's objects as fit.
    void anOdpSaveKeepsThePlaceholdersOfALayoutBeforeTheObjectsOfItsMaster()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.shapes = 9;
        auto d = deck::newPresentation();
        MasterPage *master = d->masters.first().get();
        master->items.clear();
        for (int i = 0; i < 12; ++i) {
            auto sh = std::make_shared<ShapeItem>();
            sh->rect = QRectF(10 + 5 * i, 10, 30, 20);
            master->items.push_back(sh);
        }
        MasterPage *layout = deck::addLayout(*d, master->id);
        QVERIFY(layout);
        int holders = 0;
        for (const ItemPtr &it : layout->items) holders += it->role.startsWith(QLatin1String("ph:"));
        QVERIFY(holders > 0 && holders < 8);
        auto own = std::make_shared<ShapeItem>();   // (an object of its own gives the layout a page of its own)
        own->rect = QRectF(10, 100, 30, 20);
        layout->items.push_back(own);
        deck::addSlide(*d, *layout);
        LowerLimits lowered(lim);
        const std::unique_ptr<Document> held = deck::holdToOdpReader(*d, nullptr);
        QVERIFY(held);
        const MasterPage *kept = held->master(layout->id);
        QVERIFY(kept);
        int holdersKept = 0;
        for (const ItemPtr &it : kept->items) holdersKept += it->role.startsWith(QLatin1String("ph:"));
        QCOMPARE(holdersKept, holders);
        QVERIFY(!kept->showMasterItems);
        QCOMPARE(int(kept->items.size()), 9);
        const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("holders.odp")));
        QVERIFY2(r.back, qPrintable(r.error));
        QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
    }

    // The comments of a slide: a thread and each reply is one, and the reader takes up to a limit of them.
    void anOdpSaveHoldsTheCommentsOfASlideToWhatItsReaderTakes()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.annotations = 6;
        for (const int replies : {1, 2}) {
            auto d = deck::newPresentation();
            QVector<comments::Comment> list;
            for (int i = 0; i < 3; ++i) {
                comments::Comment c;
                c.id = QStringLiteral("c%1").arg(i);
                c.author = QStringLiteral("Pat");
                c.text = QStringLiteral("thread %1").arg(i);
                for (int k = 0; k < replies; ++k) c.replies.append(comments::CommentReply{QStringLiteral("r%1_%2").arg(i).arg(k), QStringLiteral("Pat"), QString(), QDateTime(), QStringLiteral("reply")});
                list.append(c);
            }
            comments::setComments(*d->pages[0], list);
            const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("comments.odp")));
            QVERIFY2(r.back, qPrintable(r.error));
            QVERIFY2(r.opened.isEmpty(), qPrintable(r.opened.join(QLatin1Char('|'))));
            const QVector<comments::Comment> back = comments::commentsOf(*r.back->pages[0]);
            qint64 total = 0;
            for (const comments::Comment &c : back) total += 1 + c.replies.size();
            QCOMPARE(total, qint64(6));
            const QStringList said = linesWith(r.saved, QStringLiteral("more comments and replies"));
            if (replies == 1) QVERIFY2(said.isEmpty(), qPrintable(r.saved.join(QLatin1Char('|'))));
            else QCOMPARE(said, QStringList{QStringLiteral("Some slides hold more comments and replies than this kind of file keeps (6 on a slide). Comments and replies left out: 3.")});
        }
    }

    // A save that cut master pages leaves the open presentation's masters, layouts, and the pages' links to them as they were.
    void aHeldOdpSaveLeavesTheOpenMastersAsTheyWere()
    {
        PinnedLocale us;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        deck::OdpLimits lim;
        lim.masters = 2;
        lim.shapes = 9;
        auto d = deck::newPresentation();
        while (int(deck::layouts(*d).size()) < 9 * 4) QVERIFY(deck::addSlideMaster(*d));
        for (const auto &m : d->masters)
            if (deck::isSlideMaster(*m))
                for (int i = 0; i < 12; ++i) {
                    auto sh = std::make_shared<ShapeItem>();
                    sh->rect = QRectF(10 + 5 * i, 10, 30, 20);
                    m->items.push_back(sh);
                }
        d->pages.clear();
        for (const auto &m : d->masters)
            if (deck::isLayout(*m)) deck::addSlide(*d, *m);
        auto describe = [&] {
            QStringList out;
            for (const auto &m : d->masters) out << QStringLiteral("%1/%2/%3/%4").arg(m->id, m->baseId).arg(m->items.size()).arg(m->showMasterItems);
            for (const auto &p : d->pages) out << p->masterId;
            return out;
        };
        const QStringList before = describe();
        const QJsonObject json = d->snapshot().json;
        const OdpHeld r = saveHeldAndReopen(*d, lim, dir.filePath(QStringLiteral("openmasters.odp")));
        QVERIFY2(r.back, qPrintable(r.error));
        QVERIFY(!linesWith(r.saved, QStringLiteral("master pages")).isEmpty());
        QCOMPARE(describe(), before);
        QVERIFY(d->snapshot().json == json);
    }
};

JP_TEST_CLASS(DeckOdpTests)
#include "tst_deck_odp.moc"
