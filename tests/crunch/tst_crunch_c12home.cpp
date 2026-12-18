// Tests of the Home, Insert, Formulas, and Data tab items added in round 12: Icons on the sheet, Edit Links, and the rest of the small items listed with them. Every workbook is built here.
#include "../cmdsearchcheck.h"
#include "../localepin.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "office/package.h"
#include "savedok.h"
#include "findbooks.h"
#include "grid/gridview.h"
#include "app/ribbon.h"
#include "app/shapestyletools.h"
#include "app/shapetextedit.h"
#include "core/texteffects.h"
#include "text/textprops.h"
#include "../shapestylepopup.h"
#include "core/presets.h"
#include "io/zip.h"
#include "office/theme.h"
#include "app/theme.h"
#include "core/sheetobjects.h"
#include "core/printjob.h"
#include "app/protectdialogs.h"
#include "sheet/protection.h"
#include "sheet/drawing.h"
#include "../chartlookhelpers.h"
#include "../sheet/drawinghelpers.h"
#include "office/themelib.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QMimeData>
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QJsonObject>
#include <QMenu>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QUndoStack>

#include <memory>
#include <vector>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;
using namespace drawtest;

class CrunchHomeInsertTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
    }

    // Shape Effects and Text Effects are the menus every app with shapes has (the same entries as JeffDeck's): each choice on the picked shape is drawn on the sheet, is one step that undoes,
    // is written in the drawing of the file the window saves, and is drawn again when the window opens the file. Pictures and files are kept in JO_SHOT_DIR (when set) for the other suite to open.
    static QMenu *effectsMenuOf(EditWindow &e, const char *name)
    {
        e.win.w.ribbon()->buildAllTabs();
        return e.win.w.findChild<QMenu *>(QString::fromLatin1(name));
    }
    static QAction *effectsEntry(QMenu *menu, const QString &submenu, int index)
    {
        for (QAction *a : menu->actions())
            if (a->menu() && a->text() == submenu) return index < a->menu()->actions().size() ? a->menu()->actions().at(index) : nullptr;
        return nullptr;
    }
    static QImage shapeShot(EditWindow &e)
    {
        e.win.w.objects()->layer()->prepareAll();
        e.view()->viewport()->repaint();
        return e.view()->viewport()->grab().toImage();
    }
    void theShapeEffectsMenuDrawsEachEffectAndTheFileKeepsThem()
    {
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        struct Pick {
            const char *submenu;
            int entry;   // (0 is the "No" entry and 1 the separator: the presets start at 2; 3-D Rotation has no "No" entry)
            const char *name;
        };
        for (const Pick &pick : {Pick{"Shadow", 2, "shadow"}, Pick{"Reflection", 2, "reflection"}, Pick{"Glow", 2, "glow"}, Pick{"Soft Edges", 2, "softedges"}, Pick{"Bevel", 2, "bevel"}, Pick{"3-D Rotation", 1, "rotation"}}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1"})));
            QVERIFY(e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
            e.win.w.resize(1100, 900);   // (tall enough that the reflection under the shape is on the screen on every machine)
            QTRY_VERIFY(e.view()->viewport()->height() >= 500);
            QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
            crunch::SheetObjects *o = e.win.w.objects();
            auto idNow = [o] { return o->idsOf(0).front(); };   // (a change makes the object again: it has a new number)
            QMenu *menu = effectsMenuOf(e, "shapeEffectsMenu");
            QVERIFY(menu);
            QVERIFY(!o->shapeEffectsOf(0, idNow()).any());
            const QImage plain = shapeShot(e);
            QAction *entry = effectsEntry(menu, QString::fromLatin1(pick.submenu), pick.entry);
            QVERIFY2(entry, pick.submenu);
            const int steps = e.win.w.undoStack()->count();
            entry->trigger();
            QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
            QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Shape Effects"));
            QVERIFY2(o->shapeEffectsOf(0, idNow()).any(), pick.name);
            const QImage drawn = shapeShot(e);
            QVERIFY2(drawn != plain, pick.name);
            if (QLatin1String(pick.name) == QLatin1String("reflection")) {
                // (the reflection is drawn below the shape, not cut off at the shape's box: the lowest row that changed is well under the shape's bottom edge)
                int lowest = -1, shapeBottom = -1;
                for (int y = 0; y < drawn.height(); ++y)
                    for (int x = 0; x < drawn.width(); ++x) {
                        if (drawn.pixel(x, y) != plain.pixel(x, y)) lowest = y;
                    }
                const QRect box = e.view()->sheet().layout().rangeRect(7, 7, 10, 8);   // (the shape anchor)
                shapeBottom = box.bottom();
                QVERIFY2(lowest > shapeBottom + 8, qPrintable(QStringLiteral("%1 below %2").arg(lowest).arg(shapeBottom)));
            }
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY(savedOk(saved));
            const QJsonObject inFile = o->shapeEffectsOf(0, idNow()).toJson();
            {
                EditWindow back;
                back.win.w.resize(1100, 900);
                QVERIFY(back.win.open(e.copyOfFile()));
                QVERIFY(back.settle());
                QTRY_VERIFY(back.win.w.objects()->layer()->count() == 1);
                const int again = back.win.w.objects()->idsOf(0).front();
                QCOMPARE(back.win.w.objects()->shapeEffectsOf(0, again).toJson(), inFile);
                back.win.w.objects()->layer()->select(again);
                QVERIFY2(shapeShot(back) == drawn, pick.name);
            }
            if (!keep.isEmpty()) {
                QFile::remove(keep + QStringLiteral("/shapefx-crunch-%1.xlsx").arg(QLatin1String(pick.name)));
                QFile::copy(e.path, keep + QStringLiteral("/shapefx-crunch-%1.xlsx").arg(QLatin1String(pick.name)));
                plain.save(keep + QStringLiteral("/shapefx-crunch-%1-plain.png").arg(QLatin1String(pick.name)));
                drawn.save(keep + QStringLiteral("/shapefx-crunch-%1-drawn.png").arg(QLatin1String(pick.name)));
            }
            e.win.w.undoStack()->undo();
            QVERIFY(!o->shapeEffectsOf(0, idNow()).any());
            o->layer()->select(idNow());   // (an undo lets go of the shape: it is picked again)
            QCOMPARE(shapeShot(e), plain);
        }
    }

    void theTextEffectsMenuDrawsEachEffectOnTheWordsOfAShapeAndTheFileKeepsThem()
    {
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        struct Pick {
            const char *submenu;
            const char *name;
        };
        for (const Pick &pick : {Pick{"Shadow", "shadow"}, Pick{"Reflection", "reflection"}, Pick{"Glow", "glow"}}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1"})));
            QVERIFY(e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
            QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
            crunch::SheetObjects *o = e.win.w.objects();
            QVERIFY(e.win.w.setObjectFill(QColor(0xE0, 0xE0, 0xE0), false));
            CrunchWindow::ShapeTextChoices words;
            words.text = QStringLiteral("Hi there");
            words.horizontal = 1;
            words.vertical = 1;
            words.sizePoints = 20;
            words.colorHex = QStringLiteral("202080");
            e.win.w.setShapeTextAsker([&](CrunchWindow::ShapeTextChoices *x) {
                *x = words;
                return true;
            });
            e.win.w.act(QStringLiteral("object.editText"))->trigger();
            QMenu *menu = effectsMenuOf(e, "textEffectsMenu");
            QVERIFY(menu);
            const QImage plain = shapeShot(e);
            QAction *entry = effectsEntry(menu, QString::fromLatin1(pick.submenu), 2);
            QVERIFY2(entry, pick.submenu);
            const int steps = e.win.w.undoStack()->count();
            entry->trigger();
            QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
            QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Text Effects"));
            const QImage drawn = shapeShot(e);
            QVERIFY2(drawn != plain, pick.name);
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY(savedOk(saved));
            const QByteArray drawing = [&] {
                jp::office::Package p;
                QString why;
                return p.readLazyFile(e.path, &why) ? p.part(QStringLiteral("/xl/drawings/drawing1.xml")) : QByteArray();
            }();
            const int rPr = int(drawing.indexOf("<a:rPr"));
            QVERIFY(rPr > 0 && drawing.indexOf("<a:effectLst", rPr) > rPr && drawing.indexOf("<a:effectLst", rPr) < drawing.indexOf("</a:rPr>", rPr));
            QVERIFY(drawing.contains("Hi there"));
            {
                EditWindow back;
                QVERIFY(back.win.open(e.copyOfFile()));
                QVERIFY(back.settle());
                QTRY_VERIFY(back.win.w.objects()->layer()->count() == 1);
                back.win.w.objects()->layer()->select(back.win.w.objects()->idsOf(0).front());
                QVERIFY2(shapeShot(back) == drawn, pick.name);
            }
            if (!keep.isEmpty()) {
                QFile::remove(keep + QStringLiteral("/textfx-crunch-%1.xlsx").arg(QLatin1String(pick.name)));
                QFile::copy(e.path, keep + QStringLiteral("/textfx-crunch-%1.xlsx").arg(QLatin1String(pick.name)));
                plain.save(keep + QStringLiteral("/textfx-crunch-%1-plain.png").arg(QLatin1String(pick.name)));
                drawn.save(keep + QStringLiteral("/textfx-crunch-%1-drawn.png").arg(QLatin1String(pick.name)));
            }
            // "No ..." takes it off again, and the step undoes.
            QAction *none = effectsEntry(effectsMenuOf(e, "textEffectsMenu"), QString::fromLatin1(pick.submenu), 0);
            QVERIFY(none);
            none->trigger();
            QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
            e.win.w.undoStack()->undo();
            e.win.w.undoStack()->undo();
            o->layer()->select(o->idsOf(0).front());   // (an undo lets go of the shape: it is picked again)
            QCOMPARE(shapeShot(e), plain);
        }
    }

    // A shape's glow reaches past its box: inside a group it is drawn whole, as the same shape alone is (the group's picture was cut at the group's box). Pixels.
    void aGlowOnAShapeInAGroupIsDrawnWholeAsItIsOnTheShapeAlone()
    {
        QString shape = shapeElement(3, QStringLiteral("Inner"));
        shape.replace(QStringLiteral("</xdr:spPr>"), QStringLiteral("<a:effectLst><a:glow rad=\"254000\"><a:srgbClr val=\"FF0000\"><a:alpha val=\"60000\"/></a:srgbClr></a:glow></a:effectLst></xdr:spPr>"));
        const QString plainShape = shapeElement(3, QStringLiteral("Inner"));
        std::vector<std::unique_ptr<EditWindow>> windows;
        for (const auto &one : {QPair<bool, QString>(false, shape), QPair<bool, QString>(true, shape), QPair<bool, QString>(true, plainShape), QPair<bool, QString>(false, plainShape)}) {
            windows.push_back(std::make_unique<EditWindow>());
            EditWindow &e = *windows.back();
            const QString anchor = one.first ? twoCell(6, 4, 9, 8, groupElement(2, one.second, 952500, 476250)) : twoCell(6, 4, 9, 8, one.second);
            QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchor), {})));
            QVERIFY(e.settle());
            e.win.w.resize(1100, 900);
            QTRY_VERIFY(e.win.w.objects()->layer()->count() == 1);
        }
        const QImage alone = shapeShot(*windows[0]), grouped = shapeShot(*windows[1]), groupedPlain = shapeShot(*windows[2]), alonePlain = shapeShot(*windows[3]);
        QVERIFY(alone != alonePlain);   // (the glow is drawn)
        QVERIFY(grouped != groupedPlain);
        QVERIFY(grouped == alone);
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        if (!keep.isEmpty()) {
            alone.save(keep + QStringLiteral("/glow-alone-fixed.png"));
            grouped.save(keep + QStringLiteral("/glow-grouped-fixed.png"));
        }
    }

    // The page a sheet is printed on is as large as the shadow, glow, or reflection of its last object needs: a reflection under the lowest shape is on the page (it was cut off at the shape's
    // box unless something else lay below). The page of the shape alone is the page of the shape with a plain shape far below it, as far as the reflection goes. Pixels of the print.
    void theReflectionOfTheLowestShapeIsOnThePrintedPage()
    {
        const QString reflection = QStringLiteral("<a:effectLst><a:reflection blurRad=\"6350\" stA=\"50000\" endA=\"300\" endPos=\"90000\" dir=\"5400000\" sy=\"-100000\" algn=\"bl\" rotWithShape=\"0\"/></a:effectLst>");
        auto shape = [&](bool effect) {
            QString s = shapeElement(2, QStringLiteral("S"));
            if (effect) s.replace(QStringLiteral("</xdr:spPr>"), reflection + QStringLiteral("</xdr:spPr>"));
            return s;
        };
        auto page = [&](bool effect, bool filler) {
            QString anchors = twoCell(1, 6, 3, 9, shape(effect));
            if (filler) anchors += twoCell(1, 24, 3, 26, shapeElement(3, QStringLiteral("F")));
            EditWindow e;
            if (!e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {}))) return QImage();
            if (!e.settle()) return QImage();
            QString why;
            const std::unique_ptr<crunch::PrintJob> job = e.win.w.makePrintJob(crunch::PrintJobOptions(), &why);
            return job ? job->preview(0, 800) : QImage();
        };
        const QImage alone = page(true, false), withFiller = page(true, true), plainWithFiller = page(false, true), plainAlone = page(false, false);
        QVERIFY(!alone.isNull() && !withFiller.isNull() && !plainWithFiller.isNull() && !plainAlone.isNull());
        QCOMPARE(alone.size(), withFiller.size());
        // where the reflection is: the rows in which the page with the reflection differs from the one without
        int first = -1, last = -1;
        for (int y = 0; y < withFiller.height(); ++y)
            for (int x = 0; x < withFiller.width(); ++x)
                if (withFiller.pixel(x, y) != plainWithFiller.pixel(x, y)) {
                    if (first < 0) first = y;
                    last = y;
                    break;
                }
        QVERIFY(first >= 0);
        // (a shape alone, with no reflection: the rows of the reflection are empty)
        int plainLast = 0;
        for (int y = 0; y < plainAlone.height(); ++y)
            for (int x = 0; x < plainAlone.width(); ++x)
                if (plainAlone.pixel(x, y) != QColor(Qt::white).rgb()) {
                    plainLast = y;
                    break;
                }
        QVERIFY2(last > plainLast + 4, qPrintable(QStringLiteral("%1 %2").arg(last).arg(plainLast)));
        // (the page of the shape alone has the reflection whole, as the page with a shape below has it)
        QVERIFY(alone.copy(0, 0, alone.width(), last + 1) == withFiller.copy(0, 0, withFiller.width(), last + 1));
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        if (!keep.isEmpty()) {
            alone.save(keep + QStringLiteral("/print-reflection-fixed.png"));
            withFiller.save(keep + QStringLiteral("/print-reflection-filler-fixed.png"));
        }
    }

    // Text Effects on a shape that has no words yet (a file's shape with no place for words): the choice is a step, kept in the shape's empty paragraph for the words typed in it, and saved; it was
    // an entry that was on and did nothing.
    void theTextEffectsMenuOnAShapeWithNoWordsIsOneStepThatIsSaved()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(twoCell(6, 2, 9, 6, shapeElement(2, QStringLiteral("Box")))), {})));
        QVERIFY(e.settle());
        e.win.w.resize(1100, 900);
        crunch::SheetObjects *o = e.win.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        o->layer()->select(o->idsOf(0).front());
        QStringList told;
        e.win.w.setNotifier([&told](const QString &t, const QString &x) { told << t + QStringLiteral(": ") + x; });
        QAction *entry = effectsEntry(effectsMenuOf(e, "textEffectsMenu"), QStringLiteral("Glow"), 2);
        QVERIFY(entry && entry->isEnabled());
        const int steps = e.win.w.undoStack()->count();
        entry->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Text Effects"));
        QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        jp::office::Package p;
        QString why;
        QVERIFY(p.readLazyFile(e.path, &why));
        const QByteArray drawing = p.part(QStringLiteral("/xl/drawings/drawing1.xml"));
        const int end = int(drawing.indexOf("<a:endParaRPr"));
        QVERIFY(end > 0 && drawing.indexOf("<a:glow", end) > end && drawing.indexOf("<a:glow", end) < drawing.indexOf("</a:endParaRPr>", end));
        e.win.w.undoStack()->undo();
        QCOMPARE(e.win.w.undoStack()->index(), steps);
    }

    // A picked shape with no words: a file's shape with no place for words, or one made here.
    static void pickShapeWithNoWords(EditWindow &e, bool fromFile)
    {
        if (fromFile) QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(twoCell(6, 2, 9, 6, shapeElement(2, QStringLiteral("Box")))), {})));
        else QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        e.win.w.resize(1100, 900);
        crunch::SheetObjects *o = e.win.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0);
        if (fromFile) {
            QTRY_VERIFY(o->layer()->count() == 1);
            o->layer()->select(o->idsOf(0).front());
        } else {
            QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        }
    }
    static void chooseShadow(EditWindow &e)
    {
        QAction *entry = effectsEntry(effectsMenuOf(e, "textEffectsMenu"), QStringLiteral("Shadow"), 2);
        QVERIFY(entry && entry->isEnabled());
        const int steps = e.win.w.undoStack()->count();
        entry->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
    }
    // The words typed in place over the shape, as a person types them; the effects the typed letters hold in the editor go in `fx`. Escape leaves the editor and keeps the words.
    static void typeWords(EditWindow &e, QString *fx)
    {
        QTest::keyClick(e.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = e.win.w.shapeEditor();
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("Hi there"));
        if (fx)
            for (QTextBlock b = edit->document()->begin(); b.isValid(); b = b.next())
                for (auto it = b.begin(); !it.atEnd(); ++it)
                    if (it.fragment().text().contains(QStringLiteral("Hi there"))) *fx = it.fragment().charFormat().stringProperty(tp::TextFx);
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(e.settle());
        QTRY_VERIFY(!e.win.w.shapeEditor());
        e.win.w.objects()->layer()->select(e.win.w.objects()->idsOf(0).front());
    }

    // Text Effects chosen on a shape with no words yet: the words typed in it afterward take the effect. The typed letters hold it while they are typed and in the saved file, and the shape is
    // drawn as the same shape is when the effect is chosen after the words are typed. Pixels. Pictures are kept in JO_SHOT_DIR (when set).
    void wordsTypedInAShapeAfterTextEffectsWereChosenTakeTheEffect()
    {
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        for (const bool fromFile : {true, false}) {
            const QString kind = fromFile ? QStringLiteral("a file's shape") : QStringLiteral("a shape made here");
            EditWindow first;
            pickShapeWithNoWords(first, fromFile);
            chooseShadow(first);
            QString typedFx;
            typeWords(first, &typedFx);
            if (QTest::currentTestFailed()) return;
            QVERIFY2(TextEffects::fromJson(typedFx).any(), qPrintable(kind + QStringLiteral(": the typed letters hold \"") + typedFx + QLatin1Char('"')));
            const QImage drawn = shapeShot(first);
            QSignalSpy saved(&first.win.w, &CrunchWindow::saved);
            QVERIFY(first.win.w.save());
            QVERIFY(savedOk(saved));
            jp::office::Package p;
            QString why;
            QVERIFY(p.readLazyFile(first.path, &why));
            const QByteArray drawing = p.part(QStringLiteral("/xl/drawings/drawing1.xml"));
            const int words = int(drawing.indexOf("Hi there"));
            const int rPr = int(drawing.lastIndexOf("<a:rPr", words));
            QVERIFY2(words > 0 && rPr > 0, qPrintable(kind));
            const int list = int(drawing.indexOf("<a:effectLst", rPr)), close = int(drawing.indexOf("</a:rPr>", rPr));
            QVERIFY2(list > rPr && list < close && close < words, qPrintable(kind + QStringLiteral(": ") + QString::fromUtf8(drawing.mid(rPr, words - rPr))));

            // (the same words typed first, with the effect chosen after them; and the words alone)
            EditWindow after;
            pickShapeWithNoWords(after, fromFile);
            typeWords(after, nullptr);
            if (QTest::currentTestFailed()) return;
            const QImage plain = shapeShot(after);
            chooseShadow(after);
            if (QTest::currentTestFailed()) return;
            const QImage chosenAfter = shapeShot(after);
            const QString name = fromFile ? QStringLiteral("file") : QStringLiteral("made");
            if (!keep.isEmpty()) {
                drawn.save(keep + QStringLiteral("/textfx-empty-shape-%1-chosen-first.png").arg(name));
                chosenAfter.save(keep + QStringLiteral("/textfx-empty-shape-%1-chosen-after.png").arg(name));
                plain.save(keep + QStringLiteral("/textfx-empty-shape-%1-plain.png").arg(name));
            }
            QVERIFY2(plain != drawn, qPrintable(kind + QStringLiteral(": no shadow is drawn under the typed words")));
            QVERIFY2(chosenAfter == drawn, qPrintable(kind + QStringLiteral(": drawn otherwise than with the effect chosen after the words")));
        }
    }

    // On a protected sheet the effects menus are refused for a locked object as every other edit is (no step, and the notice says why), and an object the sheet leaves free takes them.
    void theEffectsMenusAreRefusedForALockedObjectOfAProtectedSheet()
    {
        for (const bool text : {false, true}) {
            for (const bool locked : {true, false}) {
                QString anchors = twoCell(6, 2, 9, 6, shapeElement(2, QStringLiteral("Box")));
                if (!locked) anchors.replace(QStringLiteral("<xdr:clientData/>"), QStringLiteral("<xdr:clientData fLocksWithSheet=\"0\"/>"));
                EditWindow e;
                QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(anchors), {})));
                QVERIFY(e.settle());
                e.win.w.resize(1100, 900);
                crunch::SheetObjects *o = e.win.w.objects();
                QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
                e.win.w.anchorHooks().protectAsker = [](ProtectRequest *) { return true; };
                e.win.w.act(QStringLiteral("protect.sheet"))->trigger();
                QVERIFY(e.win.w.session()->protectionOf(0).enabled);
                QStringList told;
                e.win.w.setNotifier([&told](const QString &t, const QString &x) { told << t + QStringLiteral(": ") + x; });
                o->layer()->select(o->idsOf(0).front());
                QCOMPARE(o->lockedOf(0, o->idsOf(0).front()), locked);
                QAction *entry = effectsEntry(effectsMenuOf(e, text ? "textEffectsMenu" : "shapeEffectsMenu"), QStringLiteral("Glow"), 2);
                QVERIFY(entry);
                const int steps = e.win.w.undoStack()->count();
                entry->trigger();
                QCOMPARE(e.win.w.undoStack()->count(), steps + (locked ? 0 : 1));
                QCOMPARE(told.isEmpty(), !locked);
            }
        }
    }

    // Frozen panes: a glow on a shape that lies over the frozen rows and columns is drawn, scrolling the sheet away and back leaves nothing behind, and Undo gives the picture before.
    void aGlowOverFrozenPanesIsDrawnAndScrollsWithoutLeavingPixels()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithDrawing({dataSheet()}, drawingPart(twoCell(1, 1, 4, 4, shapeElement(2, QStringLiteral("Box")))), {})));
        QVERIFY(e.settle());
        e.win.w.resize(1100, 900);
        crunch::SheetObjects *o = e.win.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        e.view()->selectCell(3, 2);
        e.win.w.act(QStringLiteral("view.freeze"))->trigger();
        QCOMPARE(e.view()->sheet().layout().frozenRows(), qint64(3));
        QCOMPARE(e.view()->sheet().layout().frozenCols(), qint64(2));
        o->layer()->select(o->idsOf(0).front());
        const QImage plain = shapeShot(e);
        effectsEntry(effectsMenuOf(e, "shapeEffectsMenu"), QStringLiteral("Glow"), 2)->trigger();
        o->layer()->select(o->idsOf(0).front());
        const QImage drawn = shapeShot(e);
        QVERIFY(drawn != plain);
        jp::grid::GridView::ViewState state = e.view()->viewState();
        const jp::grid::GridView::ViewState home = state;
        state.scrollY = 3000;
        e.view()->setViewState(state);
        shapeShot(e);
        e.view()->setViewState(home);
        QVERIFY(shapeShot(e) == drawn);
        e.win.w.undoStack()->undo();
        o->layer()->select(o->idsOf(0).front());
        QVERIFY(shapeShot(e) == plain);
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        if (!keep.isEmpty()) drawn.save(keep + QStringLiteral("/frozen-glow-fixed.png"));
    }

    // A workbook with macros (.xlsm) and a template (.xltx) saved by the window keep the effects of a shape and of its words: opened again, the shape is drawn as it was.
    void aSaveAsXlsmOrXltxKeepsTheEffectsOfAShape()
    {
        struct Kind {
            const char *ext, *type;
        };
        for (const Kind &kind : {Kind{"xlsm", "application/vnd.ms-excel.sheet.macroEnabled.main+xml"}, Kind{"xltx", "application/vnd.openxmlformats-officedocument.spreadsheetml.template.main+xml"}}) {
            QMap<QString, QByteArray> parts;
            QVERIFY(readZip(bookWithDrawing({dataSheet()}, drawingPart(twoCell(6, 2, 9, 6, shapeElement(2, QStringLiteral("Box"), QStringLiteral("rect"), QStringLiteral("Hi there")))), {}), parts));
            QByteArray &types = parts[QStringLiteral("[Content_Types].xml")];
            QVERIFY(types.contains("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
            types.replace("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml", kind.type);
            ZipWriter z;
            for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
            EditWindow e;
            QVERIFY(e.open(z.finish(), QStringLiteral("book.%1").arg(QLatin1String(kind.ext))));
            QVERIFY(e.settle());
            e.win.w.resize(1100, 900);
            crunch::SheetObjects *o = e.win.w.objects();
            QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
            o->layer()->select(o->idsOf(0).front());
            effectsEntry(effectsMenuOf(e, "shapeEffectsMenu"), QStringLiteral("Glow"), 2)->trigger();
            o->layer()->select(o->idsOf(0).front());
            effectsEntry(effectsMenuOf(e, "textEffectsMenu"), QStringLiteral("Shadow"), 2)->trigger();
            o->layer()->select(o->idsOf(0).front());
            const QImage drawn = shapeShot(e);
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            // (a template opens as a copy with no file of its own, so Save would ask for a name: the save is made to a path, as the answer to that question)
            e.path = e.folder.dir.filePath(QStringLiteral("saved.%1").arg(QLatin1String(kind.ext)));
            QVERIFY2(e.win.w.saveAs(e.path), kind.ext);
            QVERIFY2(savedOk(saved), kind.ext);
            QMap<QString, QByteArray> writtenParts;
            QFile written(e.path);
            QVERIFY2(written.open(QIODevice::ReadOnly) && readZip(written.readAll(), writtenParts), kind.ext);
            QVERIFY2(writtenParts[QStringLiteral("[Content_Types].xml")].contains(kind.type), kind.ext);
            EditWindow back;
            back.win.w.resize(1100, 900);
            QVERIFY(back.win.open(e.copyOfFile()));
            QVERIFY(back.settle());
            QTRY_VERIFY(back.win.w.objects()->layer()->count() == 1);
            const int id = back.win.w.objects()->idsOf(0).front();
            back.win.w.objects()->layer()->select(id);
            QVERIFY2(back.win.w.objects()->shapeEffectsOf(0, id).glow.on, kind.ext);
            QVERIFY2(shapeShot(back) == drawn, kind.ext);
        }
    }

    // A shape whose shadow comes only from its style (a reference into the theme's effects, as a shape from another program has): "No Shadow" turns that shadow off, and a Glow keeps it. Pixels.
    static QByteArray themedShapeBook(bool withEffect)
    {
        QString shape = shapeElement(2, QStringLiteral("Box"));
        shape.replace(QStringLiteral("</xdr:spPr>"), QStringLiteral("</xdr:spPr><xdr:style><a:lnRef idx=\"1\"><a:schemeClr val=\"accent1\"/></a:lnRef><a:fillRef idx=\"1\"><a:schemeClr val=\"accent1\"/></a:fillRef>"
                                                                      "<a:effectRef idx=\"%1\"><a:schemeClr val=\"accent1\"/></a:effectRef><a:fontRef idx=\"minor\"/></xdr:style>").arg(withEffect ? 2 : 0));
        QMap<QString, QByteArray> parts;
        QByteArray zip = bookWithDrawing({dataSheet()}, drawingPart(twoCell(6, 2, 9, 6, shape)), {});
        office::Theme t = office::withThemeEffects(office::defaultTheme(), office::builtinThemeEffects().at(2));
        readZip(zip, parts);
        parts[QStringLiteral("xl/theme/theme1.xml")] = office::writeTheme(t);
        parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", "<Override PartName=\"/xl/theme/theme1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.theme+xml\"/></Types>");
        parts[QStringLiteral("xl/_rels/workbook.xml.rels")].replace("</Relationships>", "<Relationship Id=\"rIdTheme1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"theme/theme1.xml\"/></Relationships>");
        ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        return z.finish();
    }
    void theShapeEffectsMenuTurnsOffAndKeepsAShadowThatTheThemeStyleGives()
    {
        QImage withNoStyle;   // (the same shape, with a style that gives no effect)
        {
            EditWindow e;
            QVERIFY(e.open(themedShapeBook(false)));
            QVERIFY(e.settle());
            e.win.w.resize(1100, 900);
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0 && e.win.w.objects()->layer()->count() == 1);
            e.win.w.objects()->layer()->select(e.win.w.objects()->idsOf(0).front());
            withNoStyle = shapeShot(e);
        }
        EditWindow e;
        QVERIFY(e.open(themedShapeBook(true)));
        QVERIFY(e.settle());
        e.win.w.resize(1100, 900);
        crunch::SheetObjects *o = e.win.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0 && o->layer()->count() == 1);
        auto pick = [&] {
            const int id = o->idsOf(0).front();   // (a change makes the object again: it has a new number)
            o->layer()->select(id);
            return id;
        };
        pick();
        QVERIFY(o->shapeEffectsOf(0, pick()).shadow.on);
        const QImage before = shapeShot(e);
        QVERIFY(before != withNoStyle);
        QMenu *menu = effectsMenuOf(e, "shapeEffectsMenu");
        QVERIFY(menu);
        // A glow keeps the shadow; "No Glow" gives back what the shape had.
        const int steps = e.win.w.undoStack()->count();
        effectsEntry(menu, QStringLiteral("Glow"), 2)->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QVERIFY(o->shapeEffectsOf(0, pick()).glow.on);
        QVERIFY(o->shapeEffectsOf(0, pick()).shadow.on);
        const QImage glowing = shapeShot(e);
        QVERIFY(glowing != before);
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        if (!keep.isEmpty()) {
            before.save(keep + QStringLiteral("/theme-shadow-crunch-before.png"));
            glowing.save(keep + QStringLiteral("/theme-shadow-crunch-glow-fixed.png"));
        }
        effectsEntry(effectsMenuOf(e, "shapeEffectsMenu"), QStringLiteral("Glow"), 0)->trigger();
        QVERIFY(o->shapeEffectsOf(0, pick()).shadow.on);
        QVERIFY(!o->shapeEffectsOf(0, pick()).glow.on);
        QVERIFY(shapeShot(e) == before);
        // "No Shadow" is a step, and the shape is drawn as one with no shadow; the file keeps that, and the step undoes.
        const int before2 = e.win.w.undoStack()->count();
        effectsEntry(effectsMenuOf(e, "shapeEffectsMenu"), QStringLiteral("Shadow"), 0)->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), before2 + 1);
        QVERIFY(!o->shapeEffectsOf(0, pick()).shadow.on);
        const QImage off = shapeShot(e);
        QVERIFY(off != before);
        QVERIFY(off == withNoStyle);
        if (!keep.isEmpty()) off.save(keep + QStringLiteral("/theme-shadow-crunch-off-fixed.png"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        {
            EditWindow back;
            back.win.w.resize(1100, 900);
            QVERIFY(back.win.open(e.copyOfFile()));
            QVERIFY(back.settle());
            QTRY_VERIFY(back.win.w.objects()->layer()->count() == 1);
            back.win.w.objects()->layer()->select(back.win.w.objects()->idsOf(0).front());
            QVERIFY(!back.win.w.objects()->shapeEffectsOf(0, back.win.w.objects()->idsOf(0).front()).shadow.on);
            QVERIFY(shapeShot(back) == off);
        }
        // A glow on a shape whose shadow was turned off has no shadow.
        effectsEntry(effectsMenuOf(e, "shapeEffectsMenu"), QStringLiteral("Glow"), 2)->trigger();
        QVERIFY(o->shapeEffectsOf(0, pick()).glow.on && !o->shapeEffectsOf(0, pick()).shadow.on);
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        pick();
        QVERIFY(shapeShot(e) == before);
    }

    // A .ods file has nowhere to put the shadow, reflection, or glow of a shape's words: the copy box says so, as it does for the shape's own effects (it was silent before).
    void aCopyAsOdsTellsThatTheTextEffectsOfAShapeAreLeftOut()
    {
        for (const char *submenu : {"Shadow", "Reflection", "Glow"}) {
            EditWindow e;
            QVERIFY(e.open(sheetOf({"A1=1"})));
            QVERIFY(e.settle());
            QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
            QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
            CrunchWindow::ShapeTextChoices words;
            words.text = QStringLiteral("Hi there");
            words.horizontal = 1;
            words.vertical = 1;
            words.sizePoints = 20;
            words.colorHex = QStringLiteral("202080");
            e.win.w.setShapeTextAsker([&](CrunchWindow::ShapeTextChoices *x) {
                *x = words;
                return true;
            });
            e.win.w.act(QStringLiteral("object.editText"))->trigger();
            QStringList told;
            e.win.w.setLossAsker([&told](const QString &, const QString &what) {
                told << what;
                return CrunchWindow::LossAnswer::Continue;
            });
            const QString ods = e.folder.dir.filePath(QStringLiteral("words.ods"));
            // (words with no effect: nothing is said about effects)
            {
                QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
                e.win.w.saveAs(ods, true);
                QTRY_VERIFY_WITH_TIMEOUT(made.count() > 0, 20000);
                QVERIFY2(!told.join(QLatin1Char(' ')).contains(QStringLiteral("effects")), qPrintable(told.join(QLatin1Char(' '))));
            }
            told.clear();
            QAction *entry = effectsEntry(effectsMenuOf(e, "textEffectsMenu"), QString::fromLatin1(submenu), 2);
            QVERIFY2(entry, submenu);
            entry->trigger();
            QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
            e.win.w.saveAs(ods, true);
            QTRY_VERIFY_WITH_TIMEOUT(made.count() > 0, 20000);
            QVERIFY2(told.join(QLatin1Char(' ')).contains(QStringLiteral("shadows and other effects of drawing objects")), submenu);
        }
    }

    // The Shape Effects and Text Effects menus as pictures for a person to look at (only when JO_SHOT_DIR names a folder).
    void theEffectsMenusAreShotWhenAFolderIsGiven()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        auto shot = [&](QMenu *m, const QString &name) {
            m->popup(QPoint(40, 40));
            QTest::qWait(0);
            QVERIFY(m->grab().save(dir + QLatin1Char('/') + name));
            m->hide();
        };
        QMenu *shape = effectsMenuOf(e, "shapeEffectsMenu"), *text = effectsMenuOf(e, "textEffectsMenu");
        QVERIFY(shape && text);
        shot(shape, QStringLiteral("menu-crunch-shape-effects.png"));
        shot(text, QStringLiteral("menu-crunch-text-effects.png"));
        for (QAction *a : text->actions())
            if (a->menu() && a->text() == QLatin1String("Glow")) shot(a->menu(), QStringLiteral("menu-crunch-text-effects-glow.png"));
    }

    // Insert > Icons: the icons the shared picker returns are put on the sheet as pictures, one step of Undo each; no choice puts nothing.
    void iconsFromTheSharedPickerAreInsertedAsPictures()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.act(QStringLiteral("insert.icons")));
        QVERIFY(e.win.w.act(QStringLiteral("insert.icons"))->isEnabled());
        e.win.w.setIconsPicker([] { return QStringList(); });
        QVERIFY(!e.win.w.insertIcons());
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
        const QStringList names = {QStringLiteral("smile-plus"), QStringLiteral("link")};
        e.win.w.setIconsPicker([names] { return names; });
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(e.win.w.insertIcons());
        crunch::SheetObjects *o = e.win.w.objects();
        QCOMPARE(o->layer()->count(), 2);
        QCOMPARE(o->kindOf(0, o->idsOf(0).front()), jp::office::sheet::ObjectKind::Picture);
        const grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        QCOMPARE(box.w, 48.0);
        QCOMPARE(box.h, 48.0);
        e.win.w.resize(1000, 600);
        e.win.w.show();
        if (qEnvironmentVariableIsSet("JC_SHOT_DIR")) QTest::qWait(1500);   // (the pictures are drawn a moment after they are put in)
        saveShot(&e.win.w, QStringLiteral("icons-on-sheet"));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        pressUndo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 1);
        pressUndo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 0);
        pressRedo(&e.win.w);
        QCOMPARE(int(o->idsOf(0).size()), 1);
    }
    // A metafile (WMF) is drawn and put on the sheet as a PNG picture of it, in proportion; a file that only looks like one is turned down.
    void aMetafileIsInsertedAsAPictureOfIt()
    {
        auto le16 = [](QByteArray &b, quint32 v) { b.append(char(v & 0xFF)).append(char((v >> 8) & 0xFF)); };
        auto le32 = [&](QByteArray &b, quint32 v) { le16(b, v & 0xFFFF); le16(b, v >> 16); };
        auto record = [&](quint32 function, const QList<quint32> &params) {
            QByteArray r;
            le32(r, quint32(3 + params.size()));
            le16(r, function);
            for (quint32 p : params) le16(r, p);
            return r;
        };
        QByteArray body = record(0x020C, {100, 200}) + record(0x020B, {0, 0});                      // window extent (height, width) and origin
        body += record(0x02FC, {0, 0x00FF, 0x0000, 0}) + record(0x012D, {0});                       // a red brush, selected
        body += record(0x041B, {100, 200, 0, 0}) + record(0x0000, {});                              // a rectangle over all of it, and the end
        QByteArray standard;
        le16(standard, 1);
        le16(standard, 9);
        le16(standard, 0x300);
        le32(standard, quint32((18 + body.size()) / 2));
        le16(standard, 1);
        le32(standard, 8);
        le16(standard, 0);
        QByteArray placeable;
        le32(placeable, 0x9AC6CDD7u);
        le16(placeable, 0);
        for (quint32 v : {0u, 0u, 200u, 100u, 96u}) le16(placeable, v);
        le32(placeable, 0);
        quint32 sum = 0;
        for (int i = 0; i < 20; i += 2) sum ^= quint32(quint8(placeable[i])) | (quint32(quint8(placeable[i + 1])) << 8);
        le16(placeable, sum);
        const QByteArray wmf = placeable + standard + body;
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(!e.win.w.insertPictureData("not a metafile at all", QStringLiteral("x.wmf")));
        QCOMPARE(e.win.w.objects()->layer()->count(), 0);
        QVERIFY(e.win.w.insertPictureData(wmf, QStringLiteral("shape.wmf")));
        crunch::SheetObjects *o = e.win.w.objects();
        QCOMPARE(o->layer()->count(), 1);
        QCOMPARE(o->kindOf(0, o->layer()->selectedId()), jp::office::sheet::ObjectKind::Picture);
        const grid::ObjectBox box = o->layer()->boxNow(o->layer()->selectedId());
        QVERIFY2(box.w > box.h * 1.5 && box.w < box.h * 2.5, qPrintable(QStringLiteral("%1 x %2").arg(box.w).arg(box.h)));
    }
    // Shape Format > Shape Styles (the gallery the apps share, libs/page/app/shapestyletools.h): a look for the picked shape (its fill, outline, and shadow), drawn on the sheet, in one step of Undo, and
    // written in the drawing of the file the window saves and opens again; the gallery is dimmed unless a shape is picked.
    void aShapeStyleGivesTheShapeItsFillOutlineAndShadow()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        e.win.w.ribbon()->buildAllTabs();
        auto *gallery = e.win.w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        QCOMPARE(gallery->items().size(), jp::kShapeStyleRows * jp::kShapeStyleSlots);
        for (const jp::GalleryItem &item : gallery->items()) QVERIFY2(!item.tip.isEmpty() && !item.icon.isNull(), qPrintable(item.id));
        QVERIFY(!gallery->isEnabled());
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        QTRY_VERIFY(gallery->isEnabled());
        const QColor want = jp::ColorRef::scheme(3).resolve(e.win.w.themeColors());
        auto shot = [&e] {
            e.win.w.objects()->layer()->prepareAll();
            e.view()->viewport()->repaint();
            return e.view()->viewport()->grab().toImage();
        };
        auto count = [](const QImage &img, const QColor &c) {
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) n += QColor(img.pixel(x, y)).rgb() == c.rgb();
            return n;
        };
        const int plain = count(shot(), want);
        const int steps = e.win.w.undoStack()->count();
        gallery->activate(QStringLiteral("1.3"));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);   // (the look is one step)
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Shape Style"));
        const QImage solid = shot();
        QVERIFY2(count(solid, want) > plain + 200, qPrintable(QStringLiteral("%1 then %2").arg(plain).arg(count(solid, want))));
        e.win.w.undoStack()->undo();
        QVERIFY(count(shot(), want) <= plain);
        e.win.w.undoStack()->redo();
        QVERIFY(count(shot(), want) > plain + 200);
        e.win.w.objects()->layer()->select(e.win.w.objects()->idsOf(0).front());   // (an undo lets go of the shape: it is picked again)
        QTRY_VERIFY(gallery->isEnabled());
        // A look with a shadow: drawn, one more step, written in the drawing as a shadow, and drawn again from the file the window saved.
        gallery->activate(QStringLiteral("2.3"));
        const QImage shadowed = shot();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 2);
        // The look's fill is drawn (its darker color), and in the bands just outside the shape's right and bottom edges the sheet is the shadow's color: gray (the look's shadow is black), darker
        // than the same places without it, and blank again further out.
        const jp::ShapeStyleEdit shadowLook = jp::shapeStyleEdit(2, 3, jp::StyledItem::Shape);
        QVERIFY(shadowLook.shadow);
        QVERIFY(count(shadowed, shadowLook.fillValue.color.resolve(e.win.w.themeColors())) > 200);
        int left = solid.width(), right = -1, top = solid.height(), bottom = -1;
        for (int y = 0; y < solid.height(); ++y)
            for (int x = 0; x < solid.width(); ++x)
                if (QColor(solid.pixel(x, y)).rgb() == want.rgb()) {
                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
        QVERIFY(right > left + 50 && bottom > top + 30);
        // (Past the selection frame, a few pixels wide: the first of the next pixels that is darker than without the shadow, and gray.)
        auto shadowAt = [&](int x0, int y0, int dx, int dy) {
            for (int k = 3; k <= 9; ++k) {
                const QColor now = QColor(shadowed.pixel(x0 + dx * k, y0 + dy * k)), then = QColor(solid.pixel(x0 + dx * k, y0 + dy * k));
                if (then.red() - now.red() > 15) return std::abs(now.red() - now.green()) <= 6 && std::abs(now.green() - now.blue()) <= 6;
            }
            return false;
        };
        QVERIFY(shadowAt(right, top + (bottom - top) / 4, 1, 0));
        QVERIFY(shadowAt(left + (right - left) / 4, bottom, 0, 1));
        QVERIFY(QColor(shadowed.pixel(right + 40, (top + bottom) / 2)) == QColor(solid.pixel(right + 40, (top + bottom) / 2)));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        {
            jp::office::Package p;
            QString why;
            QVERIFY(p.readLazyFile(e.path, &why));
            QVERIFY(p.part(QStringLiteral("/xl/drawings/drawing1.xml")).contains("outerShdw"));
        }
        const QColor darker = jp::ColorRef::scheme(3, 0, 20).resolve(e.win.w.themeColors());
        {
            EditWindow back;
            QVERIFY(back.win.open(e.copyOfFile()));
            QVERIFY(back.settle());
            QTRY_VERIFY(back.win.w.objects()->layer()->count() == 1);
            back.win.w.objects()->layer()->prepareAll();
            back.view()->viewport()->repaint();
            QVERIFY(count(back.view()->viewport()->grab().toImage(), darker) > 200);
        }
        // The gradient and double-line looks are written as they are, and the shadow of the look before them stays.
        EditWindow other;
        QVERIFY(other.open(sheetOf({"A1=1"})));
        QVERIFY(other.settle());
        QTRY_VERIFY(other.win.w.objects()->shownSheet() == 0);
        other.win.w.ribbon()->buildAllTabs();
        auto *g2 = other.win.w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(g2);
        QVERIFY(other.win.w.insertShape(QStringLiteral("rect")));
        g2->activate(QStringLiteral("2.3"));
        g2->activate(QStringLiteral("4.3"));
        g2->activate(QStringLiteral("5.3"));
        QSignalSpy savedOther(&other.win.w, &CrunchWindow::saved);
        QVERIFY(other.win.w.save());
        QVERIFY(savedOk(savedOther));
        jp::office::Package p;
        QString why;
        QVERIFY(p.readLazyFile(other.path, &why));
        const QByteArray drawing = p.part(QStringLiteral("/xl/drawings/drawing1.xml"));
        QVERIFY(drawing.contains("cmpd=\"dbl\""));
        QVERIFY(drawing.contains("outerShdw"));   // (the looks after the shadow's have none of their own, and leave it)
        // "Show all": six columns, six whole rows, nothing cut off (and a picture of it, for looking at, when the folder is named; the window theme is set only then).
        const QString shots = qEnvironmentVariable("JO_SHAPESTYLES_SHOTS");
        if (!shots.isEmpty()) {
            jp::applyUiTheme(1);
            QDir().mkpath(shots);
        }
        shapestylepopup::checkShowAll(gallery, shots.isEmpty() ? QString() : shots + QStringLiteral("/jeffcrunch-shape-styles-gallery.png"));
        if (!shots.isEmpty()) {   // (and in the dark look)
            jp::applyUiTheme(2);
            shapestylepopup::checkShowAll(gallery, shots + QStringLiteral("/jeffcrunch-shape-styles-gallery-dark.png"));
            jp::applyUiTheme(1);
        }
        if (!shots.isEmpty()) {
            e.win.w.resize(1500, 800);
            e.win.w.ribbon()->showTab(e.win.w.ribbon()->tab(QStringLiteral("Shape Format")));
            e.win.w.grab().save(shots + QStringLiteral("/jeffcrunch-shape-format-tab.png"));
        }
    }
    // In a workbook with a theme a look's colors (the solid fill and the gradient) are colors of the theme, so the shape follows a theme given later, in the file the window saves and opens again; a
    // workbook with no theme has the colors they come to; and an .ods copy has the colors they come to (a .ods file has no theme colors).
    void aLooksColorsFollowTheWorkbooksTheme()
    {
        auto count = [](const QImage &img, const QColor &c, int tolerance) {
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor p(img.pixel(x, y));
                    n += std::abs(p.red() - c.red()) <= tolerance && std::abs(p.green() - c.green()) <= tolerance && std::abs(p.blue() - c.blue()) <= tolerance;
                }
            return n;
        };
        auto shotOf = [](EditWindow &w) {
            w.win.w.objects()->layer()->prepareAll();
            w.view()->viewport()->repaint();
            return w.view()->viewport()->grab().toImage();
        };
        auto gradientOf = [](const QString &drawing) {
            const int from = drawing.indexOf(QStringLiteral("<a:gradFill")), to = drawing.indexOf(QStringLiteral("</a:gradFill>"));
            return from >= 0 && to > from ? drawing.mid(from, to - from) : QString();
        };
        // The box of the pixels of one color (the shape's, a solid look's): where the gradient is read.
        auto boxOf = [](const QImage &img, const QColor &c) {
            QRect box;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (QColor(img.pixel(x, y)).rgb() == c.rgb()) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
            return box;
        };
        // (a workbook a file has, with the theme part a new one is saved with)
        QByteArray book;
        {
            EditWindow seed;
            QVERIFY(seed.openBlank());
            QVERIFY(seed.settle());
            QSignalSpy savedSeed(&seed.win.w, &CrunchWindow::saved);
            const QString seedPath = seed.folder.dir.filePath(QStringLiteral("seed.xlsx"));
            QVERIFY(seed.win.w.saveAs(seedPath));
            QVERIFY(savedOk(savedSeed));
            QFile f(seedPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            book = f.readAll();
        }
        EditWindow e;
        QVERIFY(e.open(book));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.session()->hasTheme());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        e.win.w.ribbon()->buildAllTabs();
        auto *gallery = e.win.w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        QTRY_VERIFY(gallery->isEnabled());
        const QColor oldAccent = e.win.w.themeColors().c[jp::Accent2];
        auto themeWith = [&](const QColor &accent) {
            jp::office::Theme t = e.win.w.session()->theme();
            t.colors[jp::office::Theme::Accent2] = accent;
            t.xml = jp::office::writeTheme(t);
            return t;
        };
        const QColor newAccent(0x20, 0xA8, 0x40), lastAccent(0xB0, 0x30, 0xC0);
        gallery->activate(QStringLiteral("1.2"));
        const QImage solid = shotOf(e);
        const QRect box = boxOf(solid, oldAccent);
        QVERIFY(box.width() > 50 && box.height() > 30);
        const jp::Fill gradient = jp::shapeStyleEdit(4, 2, jp::StyledItem::Shape).fillValue;
        auto gradientEnds = [&](const QImage &img, const QRect &where) {
            const int x = where.center().x();
            return QPair<QColor, QColor>(QColor(img.pixel(x, where.top() + 6)), QColor(img.pixel(x, where.bottom() - 6)));
        };
        gallery->activate(QStringLiteral("4.2"));
        // An .ods copy has the colors they come to (a .ods file has no theme colors to hold them): opened, the shape shows the color the gradient had when the copy was made.
        const QString ods = e.folder.dir.filePath(QStringLiteral("looks.ods"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return ods; });
        QSignalSpy made(&e.win.w, &CrunchWindow::copyExported);
        QVERIFY(e.win.w.saveCopy());
        QTRY_COMPARE_WITH_TIMEOUT(made.count(), 1, 20000);
        QVERIFY(made.first().at(1).toBool());
        QFile odsFile(ods);
        QVERIFY(odsFile.open(QIODevice::ReadOnly));
        const QByteArray odsBytes = odsFile.readAll();
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(odsBytes, parts));
        QVERIFY(!parts.value(QStringLiteral("content.xml")).contains("accent2"));
        EditWindow fromOds;
        QVERIFY(fromOds.open(odsBytes, QStringLiteral("looks.ods")));
        QVERIFY(fromOds.settle());
        QTRY_VERIFY(fromOds.win.w.objects()->layer()->count() == 1);
        {
            const auto ends = gradientEnds(shotOf(fromOds), box);
            const QColor top = gradient.color.resolve(e.win.w.themeColors());
            QVERIFY2(std::abs(ends.first.red() - top.red()) <= 24 && std::abs(ends.first.green() - top.green()) <= 24 && std::abs(ends.first.blue() - top.blue()) <= 24, qPrintable(ends.first.name() + top.name()));
        }
        gallery->activate(QStringLiteral("1.2"));
        QVERIFY(e.win.w.session()->applyTheme(themeWith(newAccent), QStringLiteral("Theme")).ok);
        QVERIFY(e.win.w.themeColors().c[jp::Accent2] == newAccent);
        e.win.w.objects()->layer()->select(e.win.w.objects()->idsOf(0).front());
        QTRY_VERIFY(gallery->isEnabled());
        const QImage recolored = shotOf(e);
        QVERIFY2(count(recolored, newAccent, 0) > 200 && count(recolored, oldAccent, 0) == 0, qPrintable(QStringLiteral("%1 new, %2 old").arg(count(recolored, newAccent, 0)).arg(count(recolored, oldAccent, 0))));
        // The gradient: its two ends are the theme's color made lighter and darker, in the new theme's color too.
        gallery->activate(QStringLiteral("4.2"));
        {
            const auto ends = gradientEnds(shotOf(e), box);
            const QColor top = gradient.color.resolve(e.win.w.themeColors()), bottom = gradient.color2.resolve(e.win.w.themeColors());
            QVERIFY2(std::abs(ends.first.red() - top.red()) <= 24 && std::abs(ends.first.green() - top.green()) <= 24 && std::abs(ends.first.blue() - top.blue()) <= 24, qPrintable(ends.first.name() + top.name()));
            QVERIFY2(std::abs(ends.second.red() - bottom.red()) <= 24 && std::abs(ends.second.green() - bottom.green()) <= 24 && std::abs(ends.second.blue() - bottom.blue()) <= 24, qPrintable(ends.second.name() + bottom.name()));
        }
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        {
            jp::office::Package p;
            QString why;
            QVERIFY(p.readLazyFile(e.path, &why));
            const QString grad = gradientOf(QString::fromUtf8(p.part(QStringLiteral("/xl/drawings/drawing1.xml"))));
            QVERIFY2(grad.contains(QRegularExpression(QStringLiteral("schemeClr[^>]* val=\"accent2\""))) && !grad.contains(QStringLiteral("srgbClr")), qPrintable(grad));
        }
        // The saved workbook, opened in another window, follows a theme given there.
        {
            EditWindow back;
            QVERIFY(back.win.open(e.copyOfFile()));
            QVERIFY(back.settle());
            QTRY_VERIFY(back.win.w.objects()->layer()->count() == 1);
            jp::office::Theme t = back.win.w.session()->theme();
            t.colors[jp::office::Theme::Accent2] = lastAccent;
            t.xml = jp::office::writeTheme(t);
            QVERIFY(back.win.w.session()->applyTheme(t, QStringLiteral("Theme")).ok);
            const auto ends = gradientEnds(shotOf(back), box);
            const QColor top = gradient.color.resolve(back.win.w.themeColors());
            QVERIFY2(std::abs(ends.first.red() - top.red()) <= 24 && std::abs(ends.first.green() - top.green()) <= 24 && std::abs(ends.first.blue() - top.blue()) <= 24, qPrintable(ends.first.name() + top.name()));
        }
        // A workbook with no theme keeps the colors they come to, solid and gradient.
        EditWindow plain;
        QVERIFY(plain.open(sheetOf({"A1=1"})));
        QVERIFY(plain.settle());
        QVERIFY(!plain.win.w.session()->hasTheme());
        QTRY_VERIFY(plain.win.w.objects()->shownSheet() == 0);
        plain.win.w.ribbon()->buildAllTabs();
        auto *g2 = plain.win.w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(g2);
        QVERIFY(plain.win.w.insertShape(QStringLiteral("rect")));
        g2->activate(QStringLiteral("4.2"));
        QSignalSpy savedPlain(&plain.win.w, &CrunchWindow::saved);
        QVERIFY(plain.win.w.save());
        QVERIFY(savedOk(savedPlain));
        jp::office::Package p;
        QString why;
        QVERIFY(p.readLazyFile(plain.path, &why));
        const QString grad = gradientOf(QString::fromUtf8(p.part(QStringLiteral("/xl/drawings/drawing1.xml"))));
        QVERIFY2(grad.contains(QStringLiteral("srgbClr")) && !grad.contains(QStringLiteral("schemeClr")), qPrintable(grad));
    }
    // What a look may change: a shape keeps its dash and, when the look has none, its shadow; a line (a connector) or a picture is left as it is, and the gallery is dimmed for them.
    void aLookKeepsDashAndShadowAndLeavesALineAndAPictureAlone()
    {
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        e.win.w.ribbon()->buildAllTabs();
        auto *gallery = e.win.w.ribbon()->findChild<jp::Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        auto shot = [&e] {
            e.win.w.objects()->layer()->prepareAll();
            e.view()->viewport()->repaint();
            return e.view()->viewport()->grab().toImage();
        };
        auto drawing = [&e] {
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            const bool ok = e.win.w.save();
            if (!ok || !savedOk(saved)) return QByteArray();
            jp::office::Package p;
            QString why;
            return p.readLazyFile(e.path, &why) ? p.part(QStringLiteral("/xl/drawings/drawing1.xml")) : QByteArray();
        };
        auto pngBytes = [] {
            QImage image(40, 30, QImage::Format_RGB32);
            image.fill(QColor(200, 30, 30));
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
            return bytes;
        };
        QVERIFY(e.win.w.insertShape(QStringLiteral("rect")));
        QVERIFY(e.win.w.setObjectOutlineStyle(3, QStringLiteral("dash")));
        QVERIFY(e.win.w.setObjectOutline(QColor(200, 0, 0), false));
        QVERIFY(e.win.w.setObjectFill(QColor(), true));
        const int steps = e.win.w.undoStack()->count();
        gallery->activate(QStringLiteral("3.1"));   // an outline look
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        const QByteArray styled = drawing();
        const QRegularExpression dashed(QStringLiteral("<a:prstDash[^>]*val=\"dash\""));
        QVERIFY(styled.contains("prstDash") && QString::fromUtf8(styled).contains(dashed));
        QVERIFY(!QString::fromUtf8(styled).contains(QRegularExpression(QStringLiteral("<a:prstDash[^>]*val=\"solid\""))));
        // The outline, drawn: along its top edge the outline's color and the sheet's blank alternate (a dashed one).
        const int picked = e.win.w.objects()->layer()->selectedId();
        e.win.w.objects()->layer()->select(-1);   // (no selection frame over the outline)
        const QImage image = shot();
        const QColor outline = jp::ColorRef::scheme(1).resolve(e.win.w.themeColors());
        int top = image.height();
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (QColor(image.pixel(x, y)).rgb() == outline.rgb()) top = std::min(top, y);
        QVERIFY(top < image.height());
        int inked = 0, changes = 0;
        bool was = false;
        for (int x = 0; x < image.width(); ++x) {
            const bool on = QColor(image.pixel(x, top + 1)).rgb() == outline.rgb();
            inked += on;
            changes += on != was;
            was = on;
        }
        QVERIFY2(inked > 20 && changes >= 6, qPrintable(QStringLiteral("%1 inked, %2 changes").arg(inked).arg(changes)));
        e.win.w.objects()->layer()->select(picked);
        QTRY_VERIFY(gallery->isEnabled());
        // A shadow look, then a look with none: the shadow stays, as the drawing says.
        gallery->activate(QStringLiteral("2.1"));
        QVERIFY(drawing().contains("outerShdw"));
        gallery->activate(QStringLiteral("0.1"));
        const QByteArray after = drawing();
        QVERIFY(after.contains("outerShdw"));
        QVERIFY(QString::fromUtf8(after).contains(dashed));
        // A picture, and a line, picked: the gallery is dimmed, and a click on it (the command search can) changes nothing: no step of Undo, and the sheet is drawn as it was.
        QVERIFY(e.win.w.insertPictureData(pngBytes(), QStringLiteral("flat.png")));
        QTRY_VERIFY(!gallery->isEnabled());
        const QImage withPicture = shot();
        const int stepsNow = e.win.w.undoStack()->count();
        gallery->activate(QStringLiteral("2.1"));
        QCOMPARE(e.win.w.undoStack()->count(), stepsNow);
        QCOMPARE(shot(), withPicture);
        QVERIFY(e.win.w.insertShape(QStringLiteral("line")));
        QTRY_VERIFY(!gallery->isEnabled());
        const QImage withLine = shot();
        const int stepsLine = e.win.w.undoStack()->count();
        gallery->activate(QStringLiteral("2.1"));
        QCOMPARE(e.win.w.undoStack()->count(), stepsLine);
        QCOMPARE(shot(), withLine);
    }
    // Pictures in workbooks (Crunch:733): a GIF and a TIFF put on a sheet are kept as the file's own bytes in the .xlsx the window saves (with their types), come back as two pictures when the
    // saved file is opened, and are written into a copy saved as an .xls (the old form's picture records) and read from it again.
    void aGifAndATiffAreKeptInAnXlsxAndInAnXlsCopy()
    {
        auto bytesOf = [](const char *format, const QColor &color) {
            QImage img(24, 12, QImage::Format_RGB32);
            img.fill(color);
            QByteArray out;
            QBuffer b(&out);
            b.open(QIODevice::WriteOnly);
            img.save(&b, format);
            return out;
        };
        // (Qt reads a GIF and does not write one: a picture of one red pixel, as the format lays it out)
        const QByteArray gif = QByteArray::fromHex("47494638396101000100" "800000" "ff0000" "000000" "21f9040100000000" "2c000000000100010000" "0202440100" "3b"), tiff = bytesOf("TIFF", QColor(30, 30, 200));
        QVERIFY(gif.startsWith("GIF8"));
        QVERIFY(tiff.startsWith("II*") || tiff.startsWith("MM"));
        EditWindow e;
        QVERIFY(e.open(sheetOf({"A1=1"})));
        QVERIFY(e.settle());
        QTRY_VERIFY(e.win.w.objects()->shownSheet() == 0);
        QVERIFY(e.win.w.insertPictureData(gif, QStringLiteral("flat.gif")));
        QVERIFY(e.win.w.insertPictureData(tiff, QStringLiteral("scan.tif")));
        QCOMPARE(e.win.w.objects()->layer()->count(), 2);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        {
            jp::office::Package p;
            QString why;
            QVERIFY(p.readLazyFile(e.path, &why));
            QByteArray gifPart, tiffPart;
            for (const QString &name : p.partNames()) {
                if (name.startsWith(QLatin1String("/xl/media/"))) {
                    if (name.endsWith(QLatin1String(".gif"))) gifPart = p.part(name);
                    if (name.endsWith(QLatin1String(".tiff")) || name.endsWith(QLatin1String(".tif"))) tiffPart = p.part(name);
                }
            }
            QCOMPARE(gifPart, gif);
            QCOMPARE(tiffPart, tiff);
        }
        // The saved file opened in a window of its own has both pictures.
        {
            EditWindow again;
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
            QVERIFY(again.settle());
            QTRY_VERIFY(again.win.w.objects()->shownSheet() == 0);
            QCOMPARE(again.win.w.objects()->layer()->count(), 2);
        }
        // A copy saved as an .xls (the old form), opened again: the pictures are there.
        {
            const QString target = e.folder.dir.filePath(QStringLiteral("copy.xls"));
            QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.saveAs(target, true));
            QTRY_VERIFY(copied.count() > 0);
            QVERIFY(copied.first().at(1).toBool());
            EditWindow old;
            QFile f(target);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(old.open(f.readAll(), QStringLiteral("old.xls")));
            QVERIFY(old.settle());
            QTRY_VERIFY(old.win.w.objects()->shownSheet() == 0);
            // (the copy says what it leaves out: today that is the pictures, so the old form comes back with none)
            QVERIFY2(e.win.told.join(QLatin1Char('|')).contains(QLatin1String("pictures"), Qt::CaseInsensitive), qPrintable(e.win.told.join(QLatin1Char('|'))));
            QEXPECT_FAIL("", "Crunch:733: a copy saved as an .xls does not write the pictures of the sheet (the picture records are read, not written)", Continue);
            QCOMPARE(old.win.w.objects()->layer()->count(), 2);
        }
    }
    // Crunch:473. A chart file with a style, a font, and colors of its own (the same chart as the presentation and document the other programs' tests open: tests/chartlookhelpers.h) is the
    // chart the shared reader reads from its part in this program too, and it draws the same picture.
    void aChartKeepsTheStyleFontAndColorsTheFileGaveAndDrawsLikeTheOtherPrograms()
    {
        EditWindow e;
        QVERIFY(e.open(jp::testing::withStyledChart(jp::testing::workbookWithCharts(), jp::testing::sheetDrawingForChart()), QStringLiteral("chart.xlsx")));
        QVERIFY(e.settle());
        crunch::SheetObjects *o = e.win.w.objects();
        QTRY_VERIFY(o->shownSheet() == 0);
        const std::vector<int> ids = o->idsOf(0);
        QVERIFY(!ids.empty());
        const QString problem = jp::testing::sameLookProblem(o->chartNow(0, ids.front()));
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
    }
    // Crunch:137, JeffCrunch's side. Cells copied in a window (A1:C4 of the budget sheet, with its fonts, fills, borders, and money formats) put exactly the table that tests/data/crunch-copy/
    // budget.html holds on the clipboard, and its plain words; JeffWrite's test (tests/write/tst_write_marks.cpp) pastes that file, so the two tests together are a real copy pasted in JeffWrite.
    // (To make the file again after a change on purpose: run this test with JO_MAKE_CRUNCH_COPY set.)
    void aCopyOfStyledCellsPutsTheTableJeffWritePastesInItsOwnTest()
    {
        const PinnedLocale english;
        Folder folder;
        Window win;
        QVERIFY(win.open(folder.write(QStringLiteral("budget.xlsx"), budgetWorkbook())));
        win.w.view()->selectRange(0, 0, 3, 2);   // A1:C4
        QApplication::clipboard()->clear();
        win.w.act(QStringLiteral("edit.copy"))->trigger();
        QTRY_VERIFY(QApplication::clipboard()->mimeData() && QApplication::clipboard()->mimeData()->html().contains(QLatin1String("Household")));
        const QMimeData *md = QApplication::clipboard()->mimeData();
        const QString dir = QStringLiteral(JC_SOURCE_DIR "/tests/data/crunch-copy/");
        auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        if (qEnvironmentVariableIsSet("JO_MAKE_CRUNCH_COPY")) {
            QDir().mkpath(dir);
            QFile h(dir + QStringLiteral("budget.html")), t(dir + QStringLiteral("budget.txt"));
            QVERIFY(h.open(QIODevice::WriteOnly) && t.open(QIODevice::WriteOnly));
            h.write(md->html().toUtf8());
            t.write(md->text().toUtf8());
        }
        QVERIFY2(!read(dir + QStringLiteral("budget.html")).isEmpty(), "tests/data/crunch-copy/budget.html is missing");
        QCOMPARE(md->html().toUtf8(), read(dir + QStringLiteral("budget.html")));
        // (a Windows checkout gives the stored text file CRLF line ends; the copied text has LF: compare without the CR)
        QCOMPARE(md->text().toUtf8(), read(dir + QStringLiteral("budget.txt")).replace("\r\n", "\n"));
        QVERIFY(md->html().contains(QLatin1String("$100.00")));
        QApplication::clipboard()->clear();
    }

    // The window has the command search box, in the ribbon's top row, and its extra words name only what the app has.
    void theCommandSearchBoxIsInTheWindow()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);   // (JeffCrunch's ribbon and the command search's words)
        CrunchWindow w;
        w.resize(1000, 700);
        w.show();
        const QString problem = jptest::commandSearchProblem(w, QStringLiteral(":/crunch/cmdsearch.json"), QStringLiteral("page size"), QStringLiteral("Size"));
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
        jptest::saveCommandSearchPicture(w, QStringLiteral("jeffcrunch"), QStringLiteral("page size"));
    }
};

JP_TEST_CLASS(CrunchHomeInsertTests)
#include "tst_crunch_c12home.moc"
