// JeffDeck's tests of the effects of shapes and pictures a presentation file holds: a shadow, a glow, a reflection, and soft edges that are not changed are saved as the file had them.
#include <QDomDocument>
#include <QTemporaryDir>
#include "deckhelpers.h"
#include "app/picturetools.h"
#include "core/picturestyles.h"
#include "app/formatpane.h"
#include "app/propertyeditors.h"
#include "core/themes.h"
#include "core/shapestyles.h"
#include <QCheckBox>

class DeckShapeEffectsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }
    // Showing the Format pane is kept as a setting every later window opens with, in this program too: each test puts it back off.
    void cleanup() { Settings::get().setValue(QStringLiteral("view/formatPane"), false); }

private:
    static const QString shadowXml()
    {
        return QStringLiteral("<a:outerShdw blurRad=\"50800\" dist=\"38100\" dir=\"2700000\" sx=\"90000\" sy=\"90000\" algn=\"b\" rotWithShape=\"1\">"
                              "<a:schemeClr val=\"accent2\"><a:lumMod val=\"75000\"/><a:alpha val=\"43137\"/></a:schemeClr></a:outerShdw>");
    }
    static const QString innerShadowXml()
    {
        return QStringLiteral("<a:innerShdw blurRad=\"63500\" dist=\"25400\" dir=\"5400000\"><a:prstClr val=\"black\"><a:alpha val=\"33333\"/></a:prstClr></a:innerShdw>");
    }
    static const QString presetShadowXml()
    {
        return QStringLiteral("<a:prstShdw prst=\"shdw5\" dist=\"50800\" dir=\"2700000\"><a:srgbClr val=\"112233\"/></a:prstShdw>");
    }
    static const QString glowXml()
    {
        return QStringLiteral("<a:glow rad=\"63500\"><a:schemeClr val=\"accent1\"><a:satMod val=\"175000\"/><a:alpha val=\"40000\"/></a:schemeClr></a:glow>");
    }
    static const QString reflectionXml()
    {
        return QStringLiteral("<a:reflection blurRad=\"6350\" stA=\"52000\" endA=\"300\" endPos=\"35000\" dir=\"5400000\" fadeDir=\"5400000\" sy=\"-100000\" algn=\"bl\" rotWithShape=\"0\"/>");
    }
    static const QString softEdgeXml() { return QStringLiteral("<a:softEdge rad=\"63500\"/>"); }
    static const QString blurXml() { return QStringLiteral("<a:blur rad=\"38100\" grow=\"0\"/>"); }

    static QString swapped(QString xml, const QString &from, const QString &to) { return xml.replace(from, to); }
    static QString listOf(const QString &children) { return QStringLiteral("<a:effectLst>") + children + QStringLiteral("</a:effectLst>"); }

    // Where the shape is in the slide: on the slide, in a group.
    enum Where { Shape, Picture, Grouped };

    static QString objectXml(Where where, const QString &effects)
    {
        const QString frame = QStringLiteral("<a:xfrm><a:off x=\"914400\" y=\"914400\"/><a:ext cx=\"1828800\" cy=\"914400\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>");
        const QString shape = QStringLiteral("<p:sp><p:nvSpPr><p:cNvPr id=\"%1\" name=\"%2\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr>%3<a:solidFill><a:srgbClr val=\"336699\"/></a:solidFill>%4</p:spPr></p:sp>");
        if (where == Picture)
            return QStringLiteral("<p:pic><p:nvPicPr><p:cNvPr id=\"50\" name=\"Fx object\"/><p:cNvPicPr/><p:nvPr/></p:nvPicPr><p:blipFill><a:blip r:embed=\"rId2\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill>"
                                  "<p:spPr>%1%2</p:spPr></p:pic>").arg(frame, effects);
        if (where == Shape) return shape.arg(50).arg(QStringLiteral("Fx object"), frame, effects);
        return QStringLiteral("<p:grpSp><p:nvGrpSpPr><p:cNvPr id=\"49\" name=\"Fx group\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm><a:off x=\"914400\" y=\"914400\"/><a:ext cx=\"1828800\" cy=\"914400\"/>"
                              "<a:chOff x=\"914400\" y=\"914400\"/><a:chExt cx=\"1828800\" cy=\"914400\"/></a:xfrm></p:grpSpPr>")
            + shape.arg(50).arg(QStringLiteral("Fx object"), frame, effects) + QStringLiteral("</p:grpSp>");
    }

    static QByteArray pptxWith(Where where, const QString &effects)
    {
        Parts p = samplePptx();
        QString slide = QString::fromUtf8(p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml);
        slide.replace(QStringLiteral("</p:spTree>"), objectXml(where, effects) + QStringLiteral("</p:spTree>"));
        p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml = slide.toUtf8();
        return pack(p);
    }

    static std::unique_ptr<Document> openWith(Where where, const QString &effects)
    {
        QString err;
        return deck::importPresentation(pptxWith(where, effects), &err);
    }

    static QString savedSlideXml(const Document &d)
    {
        QMap<QString, QByteArray> zip;
        QString err;
        if (!readZip(deck::exportPresentation(d, &err), zip, &err)) return QString();
        return QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
    }

    // An element and all it holds as one line, the attributes in name order (the same for two files that say the same).
    static QString canon(const QDomElement &e)
    {
        QString out = QLatin1Char('<') + e.tagName();
        QStringList names;
        const QDomNamedNodeMap attributes = e.attributes();
        for (int i = 0; i < attributes.size(); ++i)
            if (!attributes.item(i).nodeName().startsWith(QLatin1String("xmlns"))) names << attributes.item(i).nodeName();
        names.sort();
        for (const QString &n : names) out += QLatin1Char(' ') + n + QStringLiteral("=\"") + e.attribute(n) + QLatin1Char('"');
        out += QLatin1Char('>');
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) out += canon(c);
        return out + QStringLiteral("</") + e.tagName() + QLatin1Char('>');
    }

    // The effect list in the shape properties of the object named "Fx object" in a slide, as one line; "none" for an object with no list.
    static QString effectsIn(const QString &slide)
    {
        QDomDocument dom;
        if (!dom.setContent(slide)) return QStringLiteral("unreadable");
        const QDomNodeList all = dom.elementsByTagName(QStringLiteral("p:cNvPr"));
        for (int i = 0; i < all.size(); ++i) {
            const QDomElement named = all.item(i).toElement();
            if (named.attribute(QStringLiteral("name")) != QLatin1String("Fx object")) continue;
            for (QDomElement c = named.parentNode().parentNode().firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
                if (c.tagName() == QLatin1String("p:spPr"))
                    for (QDomElement f = c.firstChildElement(); !f.isNull(); f = f.nextSiblingElement())
                        if (f.tagName() == QLatin1String("a:effectLst")) return canon(f);
        }
        return QStringLiteral("none");
    }

    static QString asWritten(const QString &list)
    {
        QDomDocument dom;
        dom.setContent(QStringLiteral("<r xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">") + list + QStringLiteral("</r>"));
        return canon(dom.documentElement().firstChildElement());
    }

    static Item *theObject(Document &d)
    {
        for (const auto &page : d.pages)
            for (const ItemPtr &it : page->items) {
                if (it->name == QLatin1String("Fx object")) return it.get();
                if (it->type() == ItemType::Group)
                    for (const ItemPtr &c : static_cast<GroupItem &>(*it).children)
                        if (c->name == QLatin1String("Fx object")) return c.get();
            }
        return nullptr;
    }

    static bool hasKept(const Item &it) { return !it.keptEffects.isEmpty() || !it.keptShadow.isEmpty() || !it.keptHeld.isEmpty(); }

    static void rowsFor(const QString &what, const QString &children)
    {
        QTest::newRow(qPrintable(what + QStringLiteral(" on a shape"))) << int(Shape) << children;
        QTest::newRow(qPrintable(what + QStringLiteral(" on a picture"))) << int(Picture) << children;
        QTest::newRow(qPrintable(what + QStringLiteral(" in a group"))) << int(Grouped) << children;
    }

private Q_SLOTS:
    void untouchedEffectsAreSavedAsTheFileHadThem_data()
    {
        QTest::addColumn<int>("where");
        QTest::addColumn<QString>("children");
        rowsFor(QStringLiteral("shadow"), shadowXml());
        rowsFor(QStringLiteral("inner shadow"), innerShadowXml());
        rowsFor(QStringLiteral("preset shadow"), presetShadowXml());
        rowsFor(QStringLiteral("glow"), glowXml());
        rowsFor(QStringLiteral("reflection"), reflectionXml());
        rowsFor(QStringLiteral("soft edges"), softEdgeXml());
        rowsFor(QStringLiteral("blur"), blurXml());
        rowsFor(QStringLiteral("all"), glowXml() + shadowXml() + reflectionXml() + softEdgeXml());
        rowsFor(QStringLiteral("blur and preset shadow"), blurXml() + glowXml() + presetShadowXml());
    }
    void untouchedEffectsAreSavedAsTheFileHadThem()
    {
        QFETCH(int, where);
        QFETCH(QString, children);
        auto d = openWith(Where(where), listOf(children));
        QVERIFY(d && theObject(*d));
        const QString expected = asWritten(listOf(children));
        QCOMPARE(effectsIn(savedSlideXml(*d)), expected);
        // Saved, opened, and saved again.
        QString err;
        auto again = deck::importPresentation(deck::exportPresentation(*d, &err), &err);
        QVERIFY(again && theObject(*again));
        QCOMPARE(effectsIn(savedSlideXml(*again)), expected);
        // The native form (what Undo, Redo, and copy and paste carry) holds it, and so does a copy.
        const ItemPtr copy = Item::fromJsonAny(theObject(*d)->toJson());
        QVERIFY(copy);
        QCOMPARE(copy->keptEffects, theObject(*d)->keptEffects);
        QCOMPARE(copy->keptShadow, theObject(*d)->keptShadow);
        QCOMPARE(copy->keptHeld, theObject(*d)->keptHeld);
        QCOMPARE(theObject(*d)->clone()->keptHeld, theObject(*d)->keptHeld);
    }

    // An effect the person changed is written from the value; the others stay as the file had them.
    void aChangedEffectIsWrittenFromItsValueAndTheOthersStayAsRead()
    {
        for (Where where : {Shape, Picture, Grouped}) {
            const QString children = glowXml() + shadowXml() + reflectionXml() + softEdgeXml();
            auto d = openWith(where, listOf(children));
            QVERIFY(d && theObject(*d));
            theObject(*d)->fx.glow.size = 11;
            const QString saved = effectsIn(savedSlideXml(*d));
            QVERIFY2(saved.contains(QStringLiteral("rad=\"139700\"")), qPrintable(saved));   // (11 points)
            QVERIFY2(!saved.contains(QStringLiteral("satMod")), qPrintable(saved));
            QVERIFY2(saved.contains(asWritten(shadowXml())), qPrintable(saved));
            QVERIFY2(saved.contains(asWritten(reflectionXml())), qPrintable(saved));
            QVERIFY2(saved.contains(asWritten(softEdgeXml())), qPrintable(saved));
            QVERIFY(saved.indexOf(QStringLiteral("a:glow")) < saved.indexOf(QStringLiteral("a:outerShdw")));
            // The shadow changed: written from the value, the glow as read.
            auto e = openWith(where, listOf(children));
            theObject(*e)->fx.shadow.blur = 9;
            const QString other = effectsIn(savedSlideXml(*e));
            QVERIFY2(other.contains(QStringLiteral("blurRad=\"114300\"")), qPrintable(other));
            QVERIFY2(!other.contains(QStringLiteral("lumMod")), qPrintable(other));
            QVERIFY2(other.contains(asWritten(glowXml())), qPrintable(other));
            QVERIFY2(other.contains(asWritten(reflectionXml())), qPrintable(other));
        }
    }

    // An effect taken off is gone; the ones left are as they were. A preset shadow the person replaces with one of the shared kind is gone with it.
    void anEffectTheUserRemovedIsGone()
    {
        for (Where where : {Shape, Picture, Grouped}) {
            auto d = openWith(where, listOf(glowXml() + shadowXml() + softEdgeXml()));
            QVERIFY(d && theObject(*d));
            theObject(*d)->fx.shadow.on = false;
            const QString saved = effectsIn(savedSlideXml(*d));
            QVERIFY2(!saved.contains(QStringLiteral("Shdw")), qPrintable(saved));
            QVERIFY2(saved.contains(asWritten(glowXml())) && saved.contains(asWritten(softEdgeXml())), qPrintable(saved));
            theObject(*d)->fx.glow.on = false;
            theObject(*d)->fx.softEdge = 0;
            QCOMPARE(effectsIn(savedSlideXml(*d)), QStringLiteral("none"));
            auto e = openWith(where, listOf(blurXml() + presetShadowXml()));
            QVERIFY(e && theObject(*e));
            theObject(*e)->fx.shadow.on = true;
            const QString replaced = effectsIn(savedSlideXml(*e));
            QVERIFY2(replaced.contains(QStringLiteral("outerShdw")) && !replaced.contains(QStringLiteral("prstShdw")), qPrintable(replaced));
            QVERIFY2(replaced.contains(asWritten(blurXml())), qPrintable(replaced));
        }
    }

    // A change in the editor and its Undo: the effects come back as the file had them.
    void undoOfAChangeBringsTheKeptEffectBack()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("t.pptx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(pptxWith(Shape, listOf(glowXml() + shadowXml())));
        }
        DeckWindow w;
        QVERIFY(w.openFile(path));
        Editor *ed = w.editor();
        const QString expected = asWritten(listOf(glowXml() + shadowXml()));
        QCOMPARE(effectsIn(savedSlideXml(*ed->doc())), expected);
        ed->beginChange(QStringLiteral("Shadow"));
        theObject(*ed->doc())->fx.shadow.distance = 7;
        ed->endChange();
        QVERIFY(effectsIn(savedSlideXml(*ed->doc())) != expected);
        ed->undo();
        QCOMPARE(effectsIn(savedSlideXml(*ed->doc())), expected);
        ed->redo();
        QVERIFY(effectsIn(savedSlideXml(*ed->doc())) != expected);
        ed->undo();
        QCOMPARE(effectsIn(savedSlideXml(*ed->doc())), expected);
    }

    // An effect that is huge, or many, is bounded where it is read: the markup kept of an effect is counted, and past the bound the effect is written from its value.
    void keptEffectsOfAHostileFileAreBounded()
    {
        const QString big = QStringLiteral("<a:glow rad=\"63500\"><a:srgbClr val=\"123456\"><a:alpha val=\"50000\" x=\"") + QString(2 * 1024 * 1024, QLatin1Char('x')) + QStringLiteral("\"/></a:srgbClr></a:glow>");
        auto d = openWith(Shape, listOf(big));
        QVERIFY(d && theObject(*d));
        QVERIFY(theObject(*d)->fx.glow.on);
        QVERIFY(theObject(*d)->keptHeld.isEmpty());
        QVERIFY(savedSlideXml(*d).size() < 200 * 1024);
        // Many effects of one kind: the markup kept is within the bound of one object.
        QString many;
        for (int i = 0; i < 150000; ++i) many += QStringLiteral("<a:glow rad=\"1\"/>");
        auto crowd = openWith(Picture, listOf(many));
        QVERIFY(crowd && theObject(*crowd));
        QVERIFY(theObject(*crowd)->keptEffects.size() <= (64 << 10));
        // Many objects, each with a list a little under the bound: all together they are kept within the file's bound.
        Parts p = samplePptx();
        QString slide = QString::fromUtf8(p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml), objects;
        const QString pad = QStringLiteral("<a:blur rad=\"1\" grow=\"0\" x=\"") + QString(50 * 1024, QLatin1Char('y')) + QStringLiteral("\"/>");
        for (int i = 0; i < 400; ++i) objects += objectXml(Shape, listOf(pad)).replace(QStringLiteral("id=\"50\""), QStringLiteral("id=\"%1\"").arg(100 + i));
        slide.replace(QStringLiteral("</p:spTree>"), objects + QStringLiteral("</p:spTree>"));
        p.data[QStringLiteral("/ppt/slides/slide1.xml")].xml = slide.toUtf8();
        QString err;
        auto many2 = deck::importPresentation(pack(p), &err);
        QVERIFY(many2);
        qint64 kept = 0;
        for (const ItemPtr &it : many2->pages[0]->items) kept += it->keptEffects.size();
        QVERIFY2(kept > 0 && kept <= (16 << 20), qPrintable(QString::number(kept)));
    }

    // A file with no effects on its shapes, and shapes made here, are saved as they were: one list each, none for none.
    void objectsWithNoEffectsInTheFileAreSavedAsBefore()
    {
        for (Where where : {Shape, Picture, Grouped}) {
            auto d = openWith(where, QString());
            QVERIFY(d && theObject(*d));
            QVERIFY(theObject(*d)->keptEffects.isEmpty() && theObject(*d)->keptShadow.isEmpty() && theObject(*d)->keptHeld.isEmpty());
            QCOMPARE(effectsIn(savedSlideXml(*d)), QStringLiteral("none"));
            theObject(*d)->fx.glow.on = true;
            theObject(*d)->fx.glow.size = 8;
            theObject(*d)->fx.softEdge = 3;
            const QString saved = effectsIn(savedSlideXml(*d));
            QVERIFY2(saved.contains(QStringLiteral("a:glow")) && saved.contains(QStringLiteral("a:softEdge")), qPrintable(saved));
        }
    }

    // Two effects of one kind in a list (an outer shadow beside an inner or a preset one): an untouched object keeps the whole list; a changed one is written from its value, and the
    // ones the values do not hold stay as the file had them.
    void twoShadowsAreSavedAsTheFileHadThem_data()
    {
        QTest::addColumn<int>("where");
        QTest::addColumn<QString>("children");
        rowsFor(QStringLiteral("outer and inner shadow"), innerShadowXml() + shadowXml());
        rowsFor(QStringLiteral("outer and preset shadow"), shadowXml() + presetShadowXml());
        rowsFor(QStringLiteral("inner and preset shadow"), innerShadowXml() + presetShadowXml());
        rowsFor(QStringLiteral("glow, two shadows, reflection"), glowXml() + innerShadowXml() + shadowXml() + reflectionXml());
        rowsFor(QStringLiteral("two glows"), glowXml() + swapped(glowXml(), QStringLiteral("63500"), QStringLiteral("12700")));
        rowsFor(QStringLiteral("two reflections"), reflectionXml() + swapped(reflectionXml(), QStringLiteral("endA=\"300\""), QStringLiteral("endA=\"500\"")));
    }
    void twoShadowsAreSavedAsTheFileHadThem()
    {
        QFETCH(int, where);
        QFETCH(QString, children);
        auto d = openWith(Where(where), listOf(children));
        QVERIFY(d && theObject(*d));
        QCOMPARE(effectsIn(savedSlideXml(*d)), asWritten(listOf(children)));
    }
    void aChangeToOneOfTwoShadowsKeepsTheOther()
    {
        for (Where where : {Shape, Picture, Grouped}) {
            auto d = openWith(where, listOf(innerShadowXml() + shadowXml() + presetShadowXml()));
            QVERIFY(d && theObject(*d));
            theObject(*d)->fx.shadow.blur = 9;
            const QString saved = effectsIn(savedSlideXml(*d));
            QVERIFY2(saved.contains(QStringLiteral("blurRad=\"114300\"")) && !saved.contains(QStringLiteral("lumMod")), qPrintable(saved));
            QVERIFY2(saved.contains(asWritten(innerShadowXml())) && saved.contains(asWritten(presetShadowXml())), qPrintable(saved));
            auto e = openWith(where, listOf(glowXml() + swapped(glowXml(), QStringLiteral("63500"), QStringLiteral("12700"))));
            QVERIFY(e && theObject(*e));
            theObject(*e)->fx.glow.size = 11;
            const QString glows = effectsIn(savedSlideXml(*e));
            QVERIFY2(glows.contains(QStringLiteral("rad=\"139700\"")) && glows.contains(QStringLiteral("rad=\"12700\"")) && glows.count(QStringLiteral("<a:satMod")) == 1, qPrintable(glows));
        }
    }

    // "No Shadow", "No Glow", "No Reflection", and "No Soft Edges" take the file's markup of their own kind with them (a preset shadow, a second glow, and the like), and no other.
    void noEffectChoicesTakeTheKeptMarkupOfTheirKind_data()
    {
        QTest::addColumn<int>("where");
        QTest::addColumn<QString>("kind");
        for (const char *kind : {"Shadow", "Glow", "Reflection", "Soft Edges"}) {
            QTest::newRow(qPrintable(QStringLiteral("%1 on a shape").arg(QLatin1String(kind)))) << int(Shape) << QString::fromLatin1(kind);
            QTest::newRow(qPrintable(QStringLiteral("%1 on a picture").arg(QLatin1String(kind)))) << int(Picture) << QString::fromLatin1(kind);
        }
    }
    void noEffectChoicesTakeTheKeptMarkupOfTheirKind()
    {
        QFETCH(int, where);
        QFETCH(QString, kind);
        struct Part { QString xml, text, kind; };
        const QString secondGlow = swapped(glowXml(), QStringLiteral("63500"), QStringLiteral("12700"));
        const QVector<Part> parts = {{glowXml(), QStringLiteral("a:glow"), QStringLiteral("Glow")}, {innerShadowXml(), QStringLiteral("a:innerShdw"), QStringLiteral("Shadow")},
                                     {shadowXml(), QStringLiteral("a:outerShdw"), QStringLiteral("Shadow")}, {presetShadowXml(), QStringLiteral("a:prstShdw"), QStringLiteral("Shadow")},
                                     {reflectionXml(), QStringLiteral("a:reflection"), QStringLiteral("Reflection")}, {softEdgeXml(), QStringLiteral("a:softEdge"), QStringLiteral("Soft Edges")}};
        const QString all = glowXml() + innerShadowXml() + shadowXml() + presetShadowXml() + reflectionXml() + softEdgeXml();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const QString &children : {all, glowXml() + secondGlow, presetShadowXml() + glowXml() + softEdgeXml()}) {
            const QString path = dir.filePath(QStringLiteral("t.pptx"));
            {
                QFile f(path);
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(pptxWith(Where(where), listOf(children)));
            }
            DeckWindow w;
            QVERIFY(w.openFile(path));
            Editor *ed = w.editor();
            Item *o = theObject(*ed->doc());
            QVERIFY(o);
            ed->select(o->id);
            QMenu menu;
            if (where == Picture) jp::fillPictureEffectsMenu(&menu, ed);
            else jp::fillShapeEffectsMenu(&menu, false, [ed](const QString &label, const EffectChange &change) { ed->forEachSelected(label, [change](Item *it) { it->changeEffects(change); }); });
            QAction *choice = nullptr;
            for (QAction *top : menu.actions())
                if (top->menu() && top->text() == kind)
                    for (QAction *a : top->menu()->actions())
                        if (a->text() == QStringLiteral("No ") + kind) choice = a;
            QVERIFY(choice);
            choice->trigger();
            const QString saved = effectsIn(savedSlideXml(*ed->doc()));
            for (const Part &p : parts) {
                if (p.kind == kind) QVERIFY2(!saved.contains(p.text), qPrintable(kind + QLatin1Char(' ') + saved));
                else if (children.contains(p.xml.left(p.xml.indexOf(QLatin1Char(' '))))) QVERIFY2(saved.contains(asWritten(p.xml)), qPrintable(kind + QLatin1Char(' ') + saved));
            }
        }
    }

    // The Format pane's boxes take an effect off the way the "No ..." choices do: a second effect of the same kind from the file goes too, the other kinds stay, and Undo brings it back.
    void paneBoxesTakeTheKeptMarkupOfTheirKind_data()
    {
        QTest::addColumn<int>("where");
        QTest::addColumn<QString>("kind");
        for (const char *kind : {"Shadow", "Glow", "Reflection", "Soft Edges"}) {
            QTest::newRow(qPrintable(QStringLiteral("%1 on a shape").arg(QLatin1String(kind)))) << int(Shape) << QString::fromLatin1(kind);
            QTest::newRow(qPrintable(QStringLiteral("%1 on a picture").arg(QLatin1String(kind)))) << int(Picture) << QString::fromLatin1(kind);
        }
    }
    void paneBoxesTakeTheKeptMarkupOfTheirKind()
    {
        QFETCH(int, where);
        QFETCH(QString, kind);
        struct Part { QString tag, kind; };
        const QVector<Part> parts = {{QStringLiteral("a:glow"), QStringLiteral("Glow")}, {QStringLiteral("a:innerShdw"), QStringLiteral("Shadow")}, {QStringLiteral("a:outerShdw"), QStringLiteral("Shadow")},
                                     {QStringLiteral("a:reflection"), QStringLiteral("Reflection")}, {QStringLiteral("a:softEdge"), QStringLiteral("Soft Edges")}};
        const QString children = glowXml() + swapped(glowXml(), QStringLiteral("63500"), QStringLiteral("12700")) + innerShadowXml() + shadowXml() + reflectionXml()
            + swapped(reflectionXml(), QStringLiteral("6350"), QStringLiteral("9525")) + softEdgeXml() + swapped(softEdgeXml(), QStringLiteral("63500"), QStringLiteral("25400"));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("t.pptx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(pptxWith(Where(where), listOf(children)));
        }
        DeckWindow w;
        QVERIFY(w.openFile(path));
        Editor *ed = w.editor();
        Item *o = theObject(*ed->doc());
        QVERIFY(o);
        ed->select(o->id);
        const QString before = effectsIn(savedSlideXml(*ed->doc()));
        w.formatSelection(FormatPane::Tab::Effects);
        const QString box = kind == QLatin1String("Shadow") ? QStringLiteral("shadowOn") : kind == QLatin1String("Glow") ? QStringLiteral("glowOn") : QStringLiteral("reflectionOn");
        if (kind == QLatin1String("Soft Edges")) {
            auto *size = w.formatPane()->findChild<NumberField *>(QStringLiteral("softEdgeSize"));
            QVERIFY(size);
            size->box()->setValue(0);
        } else {
            auto *on = w.formatPane()->findChild<QCheckBox *>(box);
            QVERIFY(on && on->isChecked());
            on->click();
        }
        const QString saved = effectsIn(savedSlideXml(*ed->doc()));
        for (const Part &p : parts) {
            if (p.kind == kind) QVERIFY2(!saved.contains(p.tag), qPrintable(kind + QLatin1Char(' ') + saved));
            else QVERIFY2(saved.contains(p.tag), qPrintable(kind + QLatin1Char(' ') + saved));
        }
        ed->undo();
        QCOMPARE(effectsIn(savedSlideXml(*ed->doc())), before);
    }

    // A theme's effects replace the effect of a shape that takes its look from a style (so what the file had of the kinds that change goes too); a shape whose effect was set by hand
    // keeps both its effect and its kept markup.
    void aThemeEffectChangeTakesTheKeptMarkupOfTheKindsItReplaces()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.show();
        Document *d = ed->doc();
        const deck::ShapeStyle style = deck::shapeStyleById(QStringLiteral("moderate:accent1"));
        QVERIFY(style.ref.on);
        const QString kept = QStringLiteral("<a:effectLst>") + blurXml() + innerShadowXml() + swapped(glowXml(), QStringLiteral("63500"), QStringLiteral("12700")) + QStringLiteral("</a:effectLst>");
        auto make = [&](const QString &name, bool byHand) {
            auto shape = std::make_shared<ShapeItem>();
            shape->shape = QStringLiteral("rect");
            shape->name = name;
            shape->rect = QRectF(100, 100, 200, 100);
            d->pages[0]->items.push_back(shape);
            deck::applyShapeStyle(*d, *shape, style.ref, *deck::styleResolverOf(*d, deck::themeMasterOf(*d, 0, QString())));
            if (byHand) shape->fx.shadow.blur = 11;
            shape->keptEffects = kept;
        };
        make(QStringLiteral("Fx object"), false);
        make(QStringLiteral("Fx by hand"), true);
        const QString before = effectsIn(savedSlideXml(*d));
        QVERIFY2(before.contains(QStringLiteral("a:outerShdw")) && before.contains(QStringLiteral("a:glow")) && before.contains(QStringLiteral("a:blur")), qPrintable(before));
        w.chooseThemeEffects(office::builtinThemeEffects().at(0));   // Flat: the style's shadow goes
        const QString after = effectsIn(savedSlideXml(*d));
        QVERIFY2(after.contains(QStringLiteral("a:blur")) && after.contains(QStringLiteral("a:glow")) && !after.contains(QStringLiteral("Shdw")), qPrintable(after));
        // The shape set by hand kept its effect, and what the file had of that kind stays with it.
        Item *byHand = nullptr;
        for (const ItemPtr &it : ed->doc()->pages[0]->items)
            if (it->name == QLatin1String("Fx by hand")) byHand = it.get();
        QVERIFY(byHand && byHand->fx.shadow.on && byHand->keptEffects == kept);
        ed->undo();
        QCOMPARE(effectsIn(savedSlideXml(*ed->doc())), before);
    }

    // Reset Picture, and a picture style, say "no effects": nothing the file had stays. The same for a shape style and the format painter.
    void resetPictureAndStylesTakeAllKeptEffects()
    {
        const QString all = blurXml() + glowXml() + innerShadowXml() + shadowXml() + presetShadowXml() + reflectionXml() + softEdgeXml();
        auto d = openWith(Picture, listOf(all));
        QVERIFY(d && theObject(*d));
        auto *pic = dynamic_cast<PictureItem *>(theObject(*d));
        QVERIFY(pic);
        QVERIFY(hasKept(*pic));
        QVERIFY(jp::resetPictureLook(pic, QSize(), false));
        QVERIFY(!hasKept(*pic));
        QCOMPARE(effectsIn(savedSlideXml(*d)), QStringLiteral("none"));
        auto e = openWith(Picture, listOf(all));
        auto *styled = dynamic_cast<PictureItem *>(theObject(*e));
        QVERIFY(styled);
        QVERIFY(jp::applyPictureStyle(styled, 0));
        QVERIFY(!hasKept(*styled));
        QVERIFY2(!effectsIn(savedSlideXml(*e)).contains(QStringLiteral("blur")), qPrintable(effectsIn(savedSlideXml(*e))));
    }

    // Kept markup that comes in through the native form (a native file, the clipboard) meets the checks the import has: the size bound, and no relationship ids.
    void keptMarkupInTheNativeFormIsCheckedLikeTheImport()
    {
        auto d = openWith(Shape, listOf(glowXml() + shadowXml() + blurXml()));
        QVERIFY(d && theObject(*d));
        const QJsonObject good = theObject(*d)->toJson();
        QVERIFY(good.contains(QStringLiteral("keptFx")) && good.contains(QStringLiteral("keptHeld")));
        // As it is: kept.
        QVERIFY(hasKept(*Item::fromJsonAny(good)));
        const QString link = QStringLiteral("<a:glow xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" rad=\"1\"><a:blip r:embed=\"rId9\"/></a:glow>");
        const QString bare = QStringLiteral("<a:glow xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" rad=\"1\"><a:blip r:embed=\"rId9\"/></a:glow>");
        const QString huge = QStringLiteral("<a:blur xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" rad=\"1\" x=\"") + QString(70 * 1024, QLatin1Char('x')) + QStringLiteral("\"/>");
        for (const QString &bad : {link, bare, huge}) {
            for (const char *key : {"keptFx", "keptShadow", "keptHeld"}) {
                QJsonObject o = good;
                if (QLatin1String(key) == QLatin1String("keptHeld")) o[QLatin1String(key)] = QJsonObject{{QStringLiteral("glow"), QJsonObject{{QStringLiteral("xml"), bad}, {QStringLiteral("value"), QJsonObject()}}}};
                else o[QLatin1String(key)] = QStringLiteral("<a:effectLst>") + bad + QStringLiteral("</a:effectLst>");
                if (QLatin1String(key) == QLatin1String("keptShadow")) o["keptShadowValue"] = QJsonObject{{QStringLiteral("on"), true}};
                const ItemPtr it = Item::fromJsonAny(o);
                QVERIFY(it);
                QVERIFY2(!hasKept(*it), key);
            }
        }
        // A table too (its bound is its own, and larger).
        auto t = std::make_shared<TableItem>();
        QJsonObject o = t->toJson();
        o["keptFx"] = QStringLiteral("<a:effectLst>") + link + QStringLiteral("</a:effectLst>");
        QVERIFY(!hasKept(*Item::fromJsonAny(o)));
    }

    // A strict-namespace file's effects are not kept (they would be written into a slide of the other namespace): they come from their values, as the writer writes them.
    void effectsInTheStrictNamespaceAreWrittenFromTheirValues()
    {
        const QString strict = QStringLiteral("<a:effectLst xmlns:a=\"http://purl.oclc.org/ooxml/drawingml/main\"><a:glow rad=\"63500\"><a:srgbClr val=\"123456\"/></a:glow>"
                                              "<a:prstShdw prst=\"shdw5\" dist=\"50800\" dir=\"2700000\"><a:srgbClr val=\"112233\"/></a:prstShdw></a:effectLst>");
        for (Where where : {Shape, Picture, Grouped}) {
            auto d = openWith(where, strict);
            QVERIFY(d && theObject(*d));
            QVERIFY(!hasKept(*theObject(*d)));
            const QString raw = savedSlideXml(*d);
            QVERIFY2(!raw.contains(QStringLiteral("purl.oclc.org")), "a foreign namespace was written");
            if (theObject(*d)->fx.glow.on) QVERIFY(effectsIn(raw).contains(QStringLiteral("a:glow")));
        }
    }

    // A table in a group keeps its fill and its style flags (header row, banded rows, and the like) through a save.
    void aTableInAGroupKeepsItsFillAndStyleFlags()
    {
        DeckWindow w;
        Editor *ed = w.editor();
        w.insertTable(2, 2);
        TableItem *t = theTable(ed);
        QVERIFY(t);
        t->header = t->banded = t->totalRow = t->firstCol = t->lastCol = t->bandedCols = true;
        t->format = QStringLiteral("{5C22544A-7EE6-4342-B048-85BDC9FD1C3A}");
        t->fill = Fill::solid(ColorRef::rgb(QColor(0xAB, 0xCD, 0xEF)));
        auto &items = ed->doc()->pages[ed->currentPage()]->items;
        auto group = std::make_shared<GroupItem>();
        for (ItemPtr &it : items)
            if (it.get() == t) {
                group->children.push_back(it);
                it = group;
            }
        group->syncRect();
        const QString saved = savedSlideXml(*ed->doc());
        QDomDocument dom;
        QVERIFY(dom.setContent(saved));
        const QDomNodeList props = dom.elementsByTagName(QStringLiteral("a:tblPr"));
        QCOMPARE(props.size(), 1);
        const QDomElement pr = props.item(0).toElement();
        QVERIFY2(pr.parentNode().parentNode().parentNode().parentNode().parentNode().toElement().tagName() == QLatin1String("p:grpSp"), "the table is not in the group when saved");
        for (const char *flag : {"firstRow", "lastRow", "firstCol", "lastCol", "bandRow", "bandCol"}) QCOMPARE(pr.attribute(QLatin1String(flag)), QStringLiteral("1"));
        QCOMPARE(pr.firstChildElement(QStringLiteral("a:solidFill")).firstChildElement().attribute(QStringLiteral("val")), QStringLiteral("ABCDEF"));
        QCOMPARE(pr.firstChildElement(QStringLiteral("a:tableStyleId")).text(), QStringLiteral("{5C22544A-7EE6-4342-B048-85BDC9FD1C3A}"));
    }
};

JP_TEST_CLASS(DeckShapeEffectsTests)
#include "tst_deck_shapefx.moc"
