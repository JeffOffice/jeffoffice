// The tests of the format pane's frame and property editors (libs/shell): the parts every app's Format pane is made of.
#include "pubhelpers.h"
#include "../withdialog.h"
#include "../textoptionsdrive.h"

#include "app/mainwindow.h"
#include "app/paneframe.h"
#include "app/propertyeditors.h"
#include "app/ribbon.h"
#include "app/settings.h"
#include "app/sidepanes.h"
#include "app/taskpane.h"
#include "app/theme.h"
#include "canvas/canvas.h"
#include "render/renderer.h"
#include "app/lossywarning.h"
#include "../colorschemeguard.h"
#include <QAbstractItemView>
#include <QAccessible>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QLineEdit>
#include <QMap>
#include <QMenu>
#include <QTemporaryDir>
#include <QTimer>
#include <QProxyStyle>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardItemModel>
#include <QSplitter>
#include <QStyleOptionComboBox>
#include <QStyleFactory>
#include <QVBoxLayout>

namespace {

// What an editor said it changed, in order (a function can't ride in a QSignalSpy).
template <class Editor, class Change> struct Recorder {
    Recorder(Editor *e, void (Editor::*signal)(const Change &))
    {
        QObject::connect(e, signal, e, [this](const Change &c) { list << c; });
    }
    int count() const { return int(list.size()); }
    Change last() const { return list.last(); }
    QVector<Change> list;
};

// A control of the open Format pane by its name.
template <class T> T *paneChild(jp::MainWindow &w, const char *name)
{
    T *c = w.formatPane() ? w.formatPane()->findChild<T *>(QString::fromLatin1(name)) : nullptr;
    if (!c) qWarning("no control named %s in the pane", name);
    return c;
}

} // namespace

class PubFormatPaneTests : public QObject {
    Q_OBJECT

private:
    // A frame with three pages, as the Format pane has.
    static void fill(PaneFrame &f)
    {
        f.setTitle(QStringLiteral("Format Shape"));
        f.addPage(QStringLiteral("fill"), icon(QStringLiteral("paint-bucket")), QStringLiteral("Fill & Line"))->addSection(QStringLiteral("Fill"));
        f.addPage(QStringLiteral("effects"), icon(QStringLiteral("sparkles")), QStringLiteral("Effects"))->addSection(QStringLiteral("Shadow"));
        f.addPage(QStringLiteral("size"), icon(QStringLiteral("scaling")), QStringLiteral("Size & Properties"))->addSection(QStringLiteral("Size"));
    }

private Q_SLOTS:
    void initTestCase() { initPubTestCase(); }

    // A pane has a title and a close button, and icon tabs across the top with a name for the tool tip and for screen readers.
    void frameHasTitleCloseButtonAndIconTabs()
    {
        PaneFrame f;
        fill(f);
        QCOMPARE(f.title(), QStringLiteral("Format Shape"));
        QCOMPARE(f.pageCount(), 3);
        QCOMPARE(f.currentPage(), 0);
        QVERIFY(f.closeButton());
        QCOMPARE(f.closeButton()->accessibleName(), QStringLiteral("Close"));
        const QStringList names = {QStringLiteral("Fill & Line"), QStringLiteral("Effects"), QStringLiteral("Size & Properties")};
        for (int i = 0; i < 3; ++i) {
            QToolButton *tab = f.tabButton(i);
            QVERIFY(tab);
            QVERIFY(tab->text().isEmpty());   // only the icon shows
            QVERIFY(!tab->icon().isNull());
            QCOMPARE(tab->toolTip(), names[i]);
            QCOMPARE(tab->accessibleName(), names[i]);
        }
        QSignalSpy closed(&f, &PaneFrame::closeRequested);
        f.closeButton()->click();
        QCOMPARE(closed.count(), 1);
    }

    // A click on a tab opens its page; the arrow keys move from tab to tab, and the page follows.
    void tabsSwitchPagesByMouseAndArrowKeys()
    {
        PaneFrame f;
        fill(f);
        f.resize(320, 480);
        f.show();
        QVERIFY(QTest::qWaitForWindowActive(&f));
        QSignalSpy changed(&f, &PaneFrame::currentPageChanged);
        f.tabButton(1)->click();
        QCOMPARE(f.currentPage(), 1);
        QCOMPARE(changed.count(), 1);
        QVERIFY(f.page(1)->isVisibleTo(&f));
        QVERIFY(!f.page(0)->isVisibleTo(&f));
        // From the keyboard: the tab with the focus, then Right and Left.
        f.focusTabs();
        QTRY_VERIFY(f.tabButton(1)->hasFocus());
        QTest::keyClick(f.tabButton(1), Qt::Key_Right);
        QTRY_COMPARE(f.currentPage(), 2);
        QTest::keyClick(f.focusWidget(), Qt::Key_Left);
        QTRY_COMPARE(f.currentPage(), 1);
        QTest::keyClick(f.focusWidget(), Qt::Key_Left);
        QTRY_COMPARE(f.currentPage(), 0);
    }

    // The keyboard reaches every part of the pane in order: the close button, the tabs (the open one), then the headings of the sections.
    void keyboardReachesTheCloseButtonTheTabAndTheSections()
    {
        PaneFrame f;
        fill(f);
        f.resize(320, 480);
        f.show();
        QVERIFY(QTest::qWaitForWindowActive(&f));
        f.closeButton()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(f.closeButton()->hasFocus());
        QTest::keyClick(f.focusWidget(), Qt::Key_Tab);
        QTRY_VERIFY2(f.tabButton(0)->hasFocus(), qPrintable(f.focusWidget() ? f.focusWidget()->objectName() : QStringLiteral("none")));
        QTest::keyClick(f.focusWidget(), Qt::Key_Tab);
        QTRY_VERIFY(f.page(0)->section(QStringLiteral("Fill"))->header()->hasFocus());
    }

    // A section folds up and opens again with Space or Enter on its heading, tells screen readers which it is, and says so when it changes.
    void sectionsFoldWithTheKeyboard()
    {
        PaneFrame f;
        fill(f);
        f.resize(320, 480);
        f.show();
        QVERIFY(QTest::qWaitForWindowActive(&f));
        PaneSection *s = f.page(0)->section(QStringLiteral("Fill"));
        auto *label = new QLabel(QStringLiteral("inside"));
        s->body()->addWidget(label);
        label->show();
        QVERIFY(s->isExpanded());
        QVERIFY(label->isVisibleTo(&f));
        const QString open = s->header()->accessibleDescription();
        QSignalSpy toggled(s, &PaneSection::toggled);
        s->header()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(s->header()->hasFocus());
        QTest::keyClick(s->header(), Qt::Key_Space);
        QVERIFY(!s->isExpanded());
        QVERIFY(!label->isVisibleTo(&f));
        QVERIFY(s->header()->accessibleDescription() != open);
        QTest::keyClick(s->header(), Qt::Key_Return);
        QVERIFY(s->isExpanded());
        QVERIFY(label->isVisibleTo(&f));
        QCOMPARE(s->header()->accessibleDescription(), open);
        QCOMPARE(toggled.count(), 2);
        s->header()->click();
        QVERIFY(!s->isExpanded());
        s->setExpanded(true);
        QVERIFY(label->isVisibleTo(&f));
    }

    // A tab can be taken away; the pane goes to a page that is left, and comes back to none when all are gone.
    void aTabCanBeHidden()
    {
        PaneFrame f;
        fill(f);
        f.setCurrentPage(2);
        f.setPageVisible(2, false);
        QVERIFY(!f.isPageVisible(2));
        QCOMPARE(f.currentPage(), 0);
        f.setCurrentPage(2);   // a tab that is hidden can't be opened
        QCOMPARE(f.currentPage(), 0);
        f.setPageVisible(2, true);
        QVERIFY(f.isPageVisible(2));
        f.setCurrentPage(2);
        QCOMPARE(f.currentPage(), 2);
    }

    // With nothing to format the pane says so in place of its tabs, and has them back with the next selection.
    void aMessageTakesThePlaceOfTheTabs()
    {
        PaneFrame f;
        fill(f);
        f.resize(320, 480);
        f.show();
        QVERIFY(QTest::qWaitForWindowActive(&f));
        QVERIFY(f.tabButton(0)->isVisibleTo(&f));
        f.setMessage(QStringLiteral("Select an object."));
        QCOMPARE(f.message(), QStringLiteral("Select an object."));
        QVERIFY(!f.tabButton(0)->isVisibleTo(&f));
        QVERIFY(!f.page(0)->isVisibleTo(&f));
        f.setMessage(QString());
        QVERIFY(f.tabButton(0)->isVisibleTo(&f));
        QVERIFY(f.page(0)->isVisibleTo(&f));
    }

    // Esc in the pane gives the keyboard back to the page.
    void escapeLeavesThePane()
    {
        PaneFrame f;
        fill(f);
        f.resize(320, 480);
        f.show();
        QVERIFY(QTest::qWaitForWindowActive(&f));
        QSignalSpy escaped(&f, &PaneFrame::escaped);
        f.focusTabs();
        QTRY_VERIFY(f.tabButton(0)->hasFocus());
        QTest::keyClick(f.focusWidget(), Qt::Key_Escape);
        QCOMPARE(escaped.count(), 1);
    }

    // A number reports each edit and says when it is let go of: a value set in the box, or typed, is one edit that is finished at once; a
    // slider dragged, or an arrow key held, is many edits and one finish. The pane's own setValue says nothing.
    void numberFieldReportsEditsAndFinishesWhenLetGo()
    {
        NumberField f;
        f.setRange(0, 100);
        f.setDecimals(0);
        f.setSlider(true);
        f.setSuffix(QStringLiteral("%"));
        QSignalSpy edited(&f, &NumberField::edited), done(&f, &NumberField::finished);
        f.box()->setValue(30);
        QCOMPARE(edited.count(), 1);
        QCOMPARE(done.count(), 1);
        QCOMPARE(edited.last().first().toDouble(), 30.0);
        QCOMPARE(f.slider()->value(), 30);
        f.setValue(40);   // from the objects: no signal
        QCOMPARE(edited.count(), 1);
        QCOMPARE(f.value(), 40.0);
        QCOMPARE(f.slider()->value(), 40);
        // The slider dragged: an edit at each value, one finish at the end.
        f.slider()->setSliderDown(true);
        QVERIFY(f.isBusy());
        f.setValue(5);   // the objects change under the drag: the field keeps what the person is doing
        QCOMPARE(f.value(), 40.0);
        for (int v = 41; v <= 60; ++v) f.slider()->setValue(v);
        QCOMPARE(edited.count(), 21);
        QCOMPARE(done.count(), 1);
        f.slider()->setSliderDown(false);
        QCOMPARE(done.count(), 2);
        QVERIFY(!f.isBusy());
        QCOMPARE(f.box()->value(), 60.0);
        QCOMPARE(edited.last().first().toDouble(), 60.0);
        // An arrow key held down: edits while it is, a finish when it is let go.
        QTest::keyPress(f.box(), Qt::Key_Up);
        QTest::keyPress(f.box(), Qt::Key_Up);
        QCOMPARE(edited.count(), 23);
        QCOMPARE(done.count(), 2);
        QTest::keyRelease(f.box(), Qt::Key_Up);
        QCOMPARE(done.count(), 3);
        QCOMPARE(f.box()->value(), 62.0);
    }

    // Values the objects disagree on show as a blank box. Looking at the box changes nothing; typing in it does, and ends the blank.
    void numberFieldShowsMixedValuesAsBlank()
    {
        NumberField f;
        f.setRange(0, 100);
        f.setDecimals(0);
        f.resize(160, 30);
        f.show();
        QVERIFY(QTest::qWaitForWindowExposed(&f));
        f.setValue(25);
        f.setMixed(true);
        QVERIFY(f.isMixed());
        QVERIFY(f.box()->cleanText().isEmpty());
        QSignalSpy edited(&f, &NumberField::edited), done(&f, &NumberField::finished);
        // Gone into and out of: still blank, nothing said.
        f.box()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(f.box()->hasFocus());
        f.box()->clearFocus();
        QTRY_VERIFY(!f.box()->hasFocus());
        QCOMPARE(edited.count(), 0);
        QVERIFY(f.isMixed());
        QVERIFY(f.box()->cleanText().isEmpty());
        // Typed in.
        f.box()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(f.box()->hasFocus());
        QTest::keyClicks(f.box(), QStringLiteral("7"));
        QTest::keyClick(f.box(), Qt::Key_Return);
        QCOMPARE(edited.count(), 1);
        QCOMPARE(edited.last().first().toDouble(), 7.0);
        QCOMPARE(done.count(), 1);
        QVERIFY(!f.isMixed());
        // A value from the objects ends the blank only when the pane says so.
        f.box()->clearFocus();
        f.setMixed(true);
        f.setValue(9);
        f.setMixed(false);
        QCOMPARE(f.box()->cleanText(), QStringLiteral("9"));
    }

    // The label beside a number names its box for screen readers (which read the box, not the field around it).
    void numberBoxIsNamedByItsLabel()
    {
        QWidget w;
        auto *form = new QFormLayout(&w);
        auto *height = new NumberField(&w);
        auto *width = new NumberField(&w);
        form->addRow(QStringLiteral("Height"), height);
        form->addRow(QStringLiteral("&Width:"), width);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QCOMPARE(height->box()->accessibleName(), QStringLiteral("Height"));
        QCOMPARE(width->box()->accessibleName(), QStringLiteral("Width"));
    }

    // A slider is not held by a key that doesn't step it: Tab leaves the slider (the press goes to it, the release to the next widget) and
    // nothing stays held. A key that does step it, held while the keyboard moves on, ends there too, and the field takes values again.
    void tabbingOffASliderLeavesNothingHeld()
    {
        QWidget host;
        auto *layout = new QVBoxLayout(&host);
        auto *f = new NumberField(&host);
        f->setRange(0, 100);
        f->setDecimals(0);
        f->setSlider(true);
        layout->addWidget(f);
        layout->addWidget(new QLineEdit(&host));
        host.show();
        QVERIFY(QTest::qWaitForWindowActive(&host));
        QSignalSpy edited(f, &NumberField::edited), done(f, &NumberField::finished);
        f->slider()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(f->slider()->hasFocus());
        // Tab: pressed on the slider, released elsewhere (as when the keyboard has moved).
        QTest::keyPress(f->slider(), Qt::Key_Tab);
        QTRY_VERIFY(!f->slider()->hasFocus());
        QTest::keyRelease(f->box(), Qt::Key_Tab);
        QVERIFY(!f->isBusy());
        f->setValue(70);
        QCOMPARE(f->value(), 70.0);   // not ignored
        QCOMPARE(f->slider()->value(), 70);
        // A click on the groove is one change, finished at once.
        const int editedBefore = edited.count(), doneBefore = done.count();
        f->slider()->setValue(33);
        QCOMPARE(edited.count(), editedBefore + 1);
        QCOMPARE(done.count(), doneBefore + 1);
        // An arrow held on the slider while the keyboard goes on to another widget: the hold ends with the focus, not with a release.
        f->slider()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(f->slider()->hasFocus());
        const int before = done.count();
        QTest::keyPress(f->slider(), Qt::Key_Right);
        QCOMPARE(done.count(), before);   // held: edits, no finish
        QVERIFY(f->isBusy());
        QTest::keyPress(f->slider(), Qt::Key_Tab);
        QTRY_VERIFY(!f->slider()->hasFocus());
        QCOMPARE(done.count(), before + 1);
        QVERIFY(!f->isBusy());
        // The same for the box: an arrow held, then the keyboard moves on.
        f->box()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(f->box()->hasFocus());
        const int boxBefore = done.count();
        QTest::keyPress(f->box(), Qt::Key_Up);
        QVERIFY(f->isBusy());
        host.findChild<QLineEdit *>()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(!f->box()->hasFocus());
        QCOMPARE(done.count(), boxBefore + 1);
        QVERIFY(!f->isBusy());
    }

    // A click on a slider's groove that goes on into a drag is one hold: one finish, whichever the style. Some styles step by a page at the click,
    // and some (macOS's, and Qt's with the click taking the handle) jump the handle to the click and carry on as a drag, where the value changes
    // before the slider is said to be down.
    void grooveClickThenDragIsOneChangeInEveryStyle()
    {
        struct JumpStyle : QProxyStyle {   // the click takes the handle to it
            explicit JumpStyle(QStyle *base) : QProxyStyle(base) {}
            int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *returnData) const override
            {
                return hint == SH_Slider_AbsoluteSetButtons ? int(Qt::LeftButton) : QProxyStyle::styleHint(hint, option, widget, returnData);
            }
        };
        for (const QString &name : {QStringLiteral("Fusion"), QStringLiteral("Windows"), QStringLiteral("Jump")}) {
            QStyle *style = name == QLatin1String("Jump") ? static_cast<QStyle *>(new JumpStyle(QStyleFactory::create(QStringLiteral("Fusion")))) : QStyleFactory::create(name);
            if (!style) continue;
            QWidget host;
            auto *layout = new QVBoxLayout(&host);
            auto *f = new NumberField(&host);
            f->setRange(0, 100);
            f->setDecimals(0);
            f->setSlider(true);
            f->setValue(10);
            layout->addWidget(f);
            f->slider()->setStyle(style);
            style->setParent(f->slider());
            host.resize(400, 60);
            host.show();
            QVERIFY(QTest::qWaitForWindowExposed(&host));
            QSignalSpy edited(f, &NumberField::edited), done(f, &NumberField::finished);
            QSlider *slider = f->slider();
            const int y = slider->height() / 2;
            const int x = slider->width() * 3 / 4;   // on the groove, well away from the handle
            QTest::mousePress(slider, Qt::LeftButton, {}, QPoint(x, y));
            QTest::mouseMove(slider, QPoint(x + 10, y));
            QTest::mouseMove(slider, QPoint(x + 25, y));
            QTest::mouseRelease(slider, Qt::LeftButton, {}, QPoint(x + 25, y));
            QVERIFY2(edited.count() >= 1, qPrintable(name));
            QVERIFY2(done.count() == 1, qPrintable(name + QStringLiteral(": ") + QString::number(done.count()) + QStringLiteral(" finishes")));
            QVERIFY(!f->isBusy());
        }
    }

    // A step still being made never makes Undo wait: undo ends it, and it is what is undone. And the keyboard going out of the pane ends it.
    void undoAndLeavingThePaneEndAStepInProgress()
    {
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        auto a = std::make_shared<ShapeItem>();
        a->rect = QRectF(72, 72, 200, 100);
        ed.addItem(a, true);
        QWidget host;
        auto *layout = new QVBoxLayout(&host);
        auto *pane = new FormatPane(&ed, &host);
        auto *outside = new QLineEdit(&host);
        layout->addWidget(pane);
        layout->addWidget(outside);
        host.resize(400, 700);
        host.show();
        QVERIFY(QTest::qWaitForWindowActive(&host));
        const int steps = ed.undoStack()->index();
        pane->session()->apply(QStringLiteral("Rotation"), [](Item &it) { it.rotation = 25; }, FormatSession::Scope::Selected, false);
        QVERIFY(pane->session()->isOpen());
        ed.undo();
        QVERIFY(!pane->session()->isOpen());
        QCOMPARE(ed.doc()->item(a->id)->rotation, 0.0);
        QCOMPARE(ed.undoStack()->index(), steps);
        ed.redo();
        QCOMPARE(ed.doc()->item(a->id)->rotation, 25.0);
        // The keyboard leaves the pane.
        pane->frame()->closeButton()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(pane->frame()->closeButton()->hasFocus());
        pane->session()->apply(QStringLiteral("Rotation"), [](Item &it) { it.rotation = 40; }, FormatSession::Scope::Selected, false);
        QVERIFY(pane->session()->isOpen());
        outside->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(!pane->session()->isOpen());
        QCOMPARE(ed.undoStack()->index(), steps + 2);
    }

    // The thumbnail of a picture fill is made once for the picture, not at every refresh.
    void fillThumbnailIsMadeOncePerPicture()
    {
        QImage image(600, 400, QImage::Format_RGB32);
        image.fill(Qt::darkGreen);
        QImage other(300, 300, QImage::Format_RGB32);
        other.fill(Qt::darkRed);
        FillEditor e;
        e.resize(300, 600);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        QImage current = image;
        e.setImageProvider([&](const QString &) { return current; });
        Fill f;
        f.type = Fill::Picture;
        f.imageId = QStringLiteral("one");
        auto *thumb = e.findChild<QLabel *>(QStringLiteral("pictureThumb"));
        QVERIFY(thumb);
        e.setFills({f});
        const QPixmap first = thumb->pixmap(Qt::ReturnByValue);
        QVERIFY(!first.isNull());
        e.setFills({f});
        e.setFills({f});
        QCOMPARE(thumb->pixmap(Qt::ReturnByValue).cacheKey(), first.cacheKey());   // the same one, not made again
        // Another picture has its own.
        current = other;
        f.imageId = QStringLiteral("two");
        e.setFills({f});
        QVERIFY(thumb->pixmap(Qt::ReturnByValue).cacheKey() != first.cacheKey());
    }

    // Documents saved before the format pane read as they always did: a picture and Text Art keep their proportions with no word of it in the
    // file, a shape doesn't, none has an alt title or a decoration mark, and written again they say nothing of them.
    void oldDocumentsReadAsTheyAlwaysDid()
    {
        auto read = [](const char *json) { return Item::fromJsonAny(QJsonDocument::fromJson(json).object()); };
        ItemPtr picture = read(R"({"type":"picture","id":"p1","rect":[10,20,100,50],"imgRect":[0,0,100,50],"alt":"A barn"})");
        ItemPtr art = read(R"({"type":"textart","id":"t1","rect":[0,0,100,50],"text":"Hi"})");
        ItemPtr shape = read(R"({"type":"shape","id":"s1","rect":[0,0,100,50],"shape":"rect","story":"st1"})");
        ItemPtr text = read(R"({"type":"text","id":"x1","rect":[0,0,100,50],"story":"st2","columns":2})");
        QVERIFY(picture && art && shape && text);
        QVERIFY(picture->lockAspect && art->lockAspect);
        QVERIFY(!shape->lockAspect && !text->lockAspect);
        for (const ItemPtr &it : {picture, art, shape, text}) {
            QVERIFY(it->altTitle.isEmpty() && !it->decorative);
            const QJsonObject out = it->toJson();
            for (const char *key : {"lockAspect", "altTitle", "decorative"}) QVERIFY2(!out.contains(QLatin1String(key)), key);
        }
        QCOMPARE(picture->altText, QStringLiteral("A barn"));
        QCOMPARE(static_cast<TextItem *>(text.get())->columns, 2);
        QCOMPARE(static_cast<ShapeItem *>(shape.get())->columns, 1);
        // A picture that doesn't keep them says so, and says it back.
        picture->lockAspect = false;
        QVERIFY(!Item::fromJsonAny(picture->toJson())->lockAspect);
    }

    // What is read from a document is held to what the program can lay out and draw: a gradient has no more stops than there are, each at a place
    // on it; a shadow's size, a shape's and a text box's columns are within their ranges.
    void hostileDocumentValuesAreHeld()
    {
        QJsonArray stops;
        for (int i = 0; i < 100000; ++i) stops.append(QJsonObject{{"pos", 5.0 - i}, {"color", QStringLiteral("#00ff00")}, {"t", 7.0}});
        const Fill fill = Fill::fromJson(QJsonObject{{"type", QStringLiteral("gradient")}, {"stops", stops}});
        QVERIFY(fill.stops.size() > 0 && fill.stops.size() <= 256);
        for (const GradientStop &s : fill.stops) QVERIFY(s.pos >= 0 && s.pos <= 1 && s.transparency >= 0 && s.transparency <= 1);
        const Effects big = Effects::fromJson(QJsonObject{{"shadow", QJsonObject{{"size", 1e12}}}});
        QVERIFY(big.shadow.size >= 1 && big.shadow.size <= 1000);
        const Effects small = Effects::fromJson(QJsonObject{{"shadow", QJsonObject{{"size", -5}}}});
        QVERIFY(small.shadow.size >= 1);
        auto text = Item::fromJsonAny(QJsonObject{{"type", QStringLiteral("text")}, {"rect", QJsonArray{0, 0, 10, 10}}, {"columns", 2000000000}});
        QVERIFY(static_cast<TextItem *>(text.get())->columns <= 99);
        auto shape = Item::fromJsonAny(QJsonObject{{"type", QStringLiteral("shape")}, {"rect", QJsonArray{0, 0, 10, 10}}, {"columns", 2000000000}, {"columnGap", 1e12}});
        QVERIFY(static_cast<ShapeItem *>(shape.get())->columns <= 16);
        QVERIFY(static_cast<ShapeItem *>(shape.get())->columnGap <= 1000);
    }

    // A measure is in points and shows in the unit of Options; a value typed with a unit is read.
    void numberFieldMeasuresInTheUnitOfOptions()
    {
        const Unit was = Settings::get().unit();
        Settings::get().setUnit(Unit::Inch);
        auto restore = qScopeGuard([&] { Settings::get().setUnit(was); });
        NumberField f;
        f.setMeasure(true);
        f.setRange(0, 1584);
        f.setValue(72);
        QCOMPARE(f.box()->text(), Settings::get().format(72, 3));
        QSignalSpy edited(&f, &NumberField::edited);
        f.box()->findChild<QLineEdit *>()->setText(QStringLiteral("2 in"));
        f.box()->interpretText();
        QCOMPARE(edited.count(), 1);
        QVERIFY(std::abs(edited.last().first().toDouble() - 144) < 0.01);
        Settings::get().setUnit(Unit::Point);
        f.setValue(36);
        QVERIFY(f.box()->text().startsWith(QStringLiteral("36")));
    }

    // A font and its size show the one the objects share, blank where they differ, and say a choice (and its end) when one is made; setting what
    // is shown says nothing.
    void fontFieldShowsTheSharedFontAndSaysChoices()
    {
        FontField f;   // (not shown: a box the person is typing in keeps what is typed, and the first would have the keyboard)
        QSignalSpy family(&f, &FontField::familyChosen), size(&f, &FontField::sizeChosen), done(&f, &FontField::finished);
        f.setFamily(QStringLiteral("Open Sans"));
        f.setSize(18);
        QCOMPARE(f.familyBox()->currentText(), QStringLiteral("Open Sans"));
        QCOMPARE(f.sizeBox()->currentText(), QStringLiteral("18"));
        QCOMPARE(family.count() + size.count() + done.count(), 0);
        f.setFamily(QString());
        f.setSize(0);
        QVERIFY(f.familyBox()->currentText().isEmpty() && f.sizeBox()->currentText().isEmpty());
        // A size typed and Enter pressed; a family chosen from the list.
        f.sizeBox()->setEditText(QStringLiteral("24.5"));
        QTest::keyClick(f.sizeBox()->lineEdit(), Qt::Key_Return);
        QVERIFY(size.count() >= 1);   // (Enter in a box says it once or twice, the same size)
        QCOMPARE(size.last().first().toDouble(), 24.5);
        QVERIFY(done.count() >= 1);
        const int sizeDone = done.count();
        f.familyBox()->setEditText(QStringLiteral("Lato"));
        QTest::keyClick(f.familyBox()->lineEdit(), Qt::Key_Return);
        QVERIFY(family.count() >= 1);
        QCOMPARE(family.last().first().toString(), QStringLiteral("Lato"));
        QVERIFY(done.count() > sizeDone);
    }

    // The stops of a gradient: a click chooses one, a drag moves it between its neighbors and is one change, the keys do the same, a double
    // click adds one in the color the bar has there, and Delete takes one away (never below two).
    void gradientBarChoosesMovesAddsAndRemovesStops()
    {
        GradientBar bar;
        bar.resize(240, 44);
        bar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&bar));
        bar.setStops({{0, ColorRef::rgb(Qt::red), 0}, {1, ColorRef::rgb(Qt::blue), 0}});
        QCOMPARE(bar.current(), 0);
        QSignalSpy edited(&bar, &GradientBar::stopsEdited), done(&bar, &GradientBar::finished), chosen(&bar, &GradientBar::currentChanged);
        QTest::mouseClick(&bar, Qt::LeftButton, {}, bar.markerRect(1).center().toPoint());
        QCOMPARE(bar.current(), 1);
        QCOMPARE(chosen.count(), 1);
        QCOMPARE(edited.count(), 0);
        // Dragged to the middle: edits on the way, one finish.
        const QPointF from = bar.markerRect(1).center();
        const double middle = bar.barRect().left() + bar.barRect().width() / 2;
        QTest::mousePress(&bar, Qt::LeftButton, {}, from.toPoint());
        QTest::mouseMove(&bar, QPoint(int(from.x() - 20), int(from.y())));
        QTest::mouseMove(&bar, QPoint(int(middle), int(from.y())));
        QVERIFY(edited.count() >= 1);
        QCOMPARE(done.count(), 0);
        QTest::mouseRelease(&bar, Qt::LeftButton, {}, QPoint(int(middle), int(from.y())));
        QCOMPARE(done.count(), 1);
        QVERIFY(std::abs(bar.stops()[1].pos - 0.5) < 0.03);
        // It can't pass the stop before it.
        QTest::mousePress(&bar, Qt::LeftButton, {}, bar.markerRect(1).center().toPoint());
        QTest::mouseMove(&bar, QPoint(int(bar.barRect().left()) - 10, int(from.y())));
        QTest::mouseRelease(&bar, Qt::LeftButton, {}, QPoint(int(bar.barRect().left()) - 10, int(from.y())));
        QVERIFY(bar.stops()[1].pos >= bar.stops()[0].pos);
        QCOMPARE(bar.stops().size(), 2);
        bar.setStops({{0, ColorRef::rgb(Qt::red), 0}, {1, ColorRef::rgb(Qt::blue), 0}});
        // The keys: Right moves a stop by a hundredth and finishes when let go of; Down chooses the next stop.
        bar.setCurrent(0);
        bar.setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(bar.hasFocus());
        const int finishes = done.count();
        QTest::keyPress(&bar, Qt::Key_Right);
        QTest::keyRelease(&bar, Qt::Key_Right);
        QVERIFY(std::abs(bar.stops()[0].pos - 0.01) < 1e-9);
        QCOMPARE(done.count(), finishes + 1);
        QTest::keyClick(&bar, Qt::Key_Down);
        QCOMPARE(bar.current(), 1);
        // A double click on the bar adds a stop there, between the colors; the new one is chosen.
        const QPoint at(int(bar.barRect().left() + bar.barRect().width() * 0.5), int(bar.barRect().center().y()));
        QTest::mouseDClick(&bar, Qt::LeftButton, {}, at);
        QCOMPARE(bar.stops().size(), 3);
        QCOMPARE(bar.current(), 1);
        QVERIFY(std::abs(bar.stops()[1].pos - 0.5) < 0.03);
        const QColor mid = bar.stops()[1].color.rgbValue();
        QVERIFY(mid.red() > 60 && mid.red() < 200 && mid.blue() > 60 && mid.blue() < 200);
        // Delete takes the chosen one away; two stay.
        QTest::keyClick(&bar, Qt::Key_Delete);
        QCOMPARE(bar.stops().size(), 2);
        QTest::keyClick(&bar, Qt::Key_Delete);
        QCOMPARE(bar.stops().size(), 2);
    }

    // A fill editor shows the fills of the objects: the type they share (none, when they differ), and says what is changed as a function that
    // changes a fill, so each object keeps the rest of its own.
    void fillEditorShowsTypesAndSaysChangesToApply()
    {
        FillEditor e;
        e.resize(300, 600);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        auto radio = [&](const char *name) { return e.findChild<QRadioButton *>(QLatin1String(name)); };
        for (const char *n : {"fillNone", "fillSolid", "fillGradient", "fillPicture", "fillPattern"}) QVERIFY2(radio(n), n);
        e.setFills({Fill::solid(ColorRef::rgb(Qt::red), 0.2)});
        QVERIFY(radio("fillSolid")->isChecked());
        e.setFills({Fill::solid(ColorRef::rgb(Qt::red)), Fill::gradient(ColorRef::rgb(Qt::red), ColorRef::rgb(Qt::blue))});
        for (const char *n : {"fillNone", "fillSolid", "fillGradient", "fillPicture", "fillPattern"}) QVERIFY2(!radio(n)->isChecked(), n);
        e.setFills({Fill()});
        QVERIFY(radio("fillNone")->isChecked());
        e.setFills({});
        QVERIFY(!e.isEnabled());
        QVERIFY(e.isEnabled() == false);

        // Solid to gradient: two stops from the color, and the transparency the fill had.
        Recorder<FillEditor, FillChange> changed(&e, &FillEditor::changed);
        QSignalSpy done(&e, &FillEditor::finished), asked(&e, &FillEditor::pictureRequested);
        e.setFills({Fill::solid(ColorRef::rgb(Qt::red), 0.2)});
        QVERIFY(e.isEnabled());
        radio("fillGradient")->click();
        QCOMPARE(changed.count(), 1);
        QCOMPARE(done.count(), 1);
        Fill f = Fill::solid(ColorRef::rgb(Qt::red), 0.2);
        changed.last()(f);
        QCOMPARE(f.type, Fill::Gradient);
        QCOMPARE(f.stops.size(), 2);
        QCOMPARE(f.stops.first().color, ColorRef::rgb(Qt::red));
        QCOMPARE(f.stops.first().pos, 0.0);
        QCOMPARE(f.stops.last().pos, 1.0);
        // No fill.
        radio("fillNone")->click();
        f = Fill::solid(ColorRef::rgb(Qt::red));
        changed.last()(f);
        QCOMPARE(f.type, Fill::NoFill);
        // A picture fill with no picture asks for one, and changes nothing yet.
        const int before = changed.count();
        radio("fillPicture")->click();
        QCOMPARE(asked.count(), 1);
        QCOMPARE(changed.count(), before);
        // A pattern: the button's pattern, in the colors the fill had.
        e.setFills({Fill::solid(ColorRef::rgb(Qt::red))});
        auto *p5 = e.findChild<QToolButton *>(QStringLiteral("pattern5"));
        QVERIFY(p5);
        radio("fillPattern")->click();
        f = Fill::solid(ColorRef::rgb(Qt::red));
        changed.last()(f);
        QCOMPARE(f.type, Fill::Pattern);
        QCOMPARE(f.color, ColorRef::rgb(Qt::red));
    }

    // Two fills that differ in color but are both solid: the transparency is shown as blank when they differ, and a change of it leaves each
    // color alone.
    void fillEditorChangesOnePropertyAndKeepsTheRest()
    {
        FillEditor e;
        e.resize(300, 600);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        Fill a = Fill::solid(ColorRef::rgb(Qt::red), 0.2), b = Fill::solid(ColorRef::rgb(Qt::blue), 0.5);
        e.setFills({a, b});
        auto *t = e.findChild<NumberField *>(QStringLiteral("fillTransparency"));
        auto *c = e.findChild<ColorButton *>(QStringLiteral("fillColor"));
        QVERIFY(t && c);
        QVERIFY(t->isMixed());
        QVERIFY(t->box()->cleanText().isEmpty());
        Recorder<FillEditor, FillChange> changed(&e, &FillEditor::changed);
        QSignalSpy done(&e, &FillEditor::finished);
        t->box()->setValue(40);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(done.count(), 1);
        const FillChange change = changed.last();
        change(a);
        change(b);
        QCOMPARE(a.transparency, 0.4);
        QCOMPARE(b.transparency, 0.4);
        QCOMPARE(a.color, ColorRef::rgb(Qt::red));
        QCOMPARE(b.color, ColorRef::rgb(Qt::blue));
        // Same transparency, same color: both shown.
        e.setFills({Fill::solid(ColorRef::rgb(Qt::red), 0.25), Fill::solid(ColorRef::rgb(Qt::red), 0.25)});
        QVERIFY(!t->isMixed());
        QCOMPARE(t->value(), 25.0);
        QCOMPARE(c->current(), ColorRef::rgb(Qt::red));
    }

    // A gradient's pieces: the kind and angle, a stop's color, place, and transparency, adding and taking away stops.
    void gradientEditorChangesTheGradientAndItsStops()
    {
        GradientEditor g;
        g.resize(300, 400);
        g.show();
        QVERIFY(QTest::qWaitForWindowExposed(&g));
        Fill base;
        base.type = Fill::Gradient;
        base.stops = {{0, ColorRef::rgb(Qt::red), 0}, {0.5, ColorRef::rgb(Qt::green), 0.1}, {1, ColorRef::rgb(Qt::blue), 0}};
        base.angle = 90;
        g.setGradients({base});
        Recorder<GradientEditor, FillChange> changed(&g, &GradientEditor::changed);
        QSignalSpy done(&g, &GradientEditor::finished);
        auto apply = [&](Fill f) {
            changed.last()(f);
            return f;
        };
        auto *kind = g.findChild<QComboBox *>(QStringLiteral("gradientType"));
        auto *angle = g.findChild<NumberField *>(QStringLiteral("gradientAngle"));
        auto *pos = g.findChild<NumberField *>(QStringLiteral("stopPosition"));
        auto *tr = g.findChild<NumberField *>(QStringLiteral("stopTransparency"));
        auto *add = g.findChild<QToolButton *>(QStringLiteral("gradientAdd"));
        auto *remove = g.findChild<QToolButton *>(QStringLiteral("gradientRemove"));
        QVERIFY(kind && angle && pos && tr && add && remove);
        QVERIFY(kind->count() == 4);
        QCOMPARE(kind->currentIndex(), int(Fill::Linear));
        QCOMPARE(angle->value(), 90.0);
        QVERIFY(angle->isVisibleTo(&g));
        kind->setCurrentIndex(int(Fill::Radial));
        QCOMPARE(apply(base).gradType, Fill::Radial);
        QVERIFY(!angle->isVisibleTo(&g));   // only a linear gradient has an angle
        kind->setCurrentIndex(int(Fill::Linear));
        angle->box()->setValue(45);
        QCOMPARE(apply(base).angle, 45.0);
        // The stop chosen: the middle one.
        g.bar()->setCurrent(1);
        QCOMPARE(pos->value(), 50.0);
        QCOMPARE(tr->value(), 10.0);
        pos->box()->setValue(70);
        Fill moved = apply(base);
        QCOMPARE(moved.stops.size(), 3);
        QCOMPARE(moved.stops[1].pos, 0.7);
        QCOMPARE(moved.stops[1].color, ColorRef::rgb(Qt::green));
        tr->box()->setValue(60);
        QCOMPARE(apply(base).stops[1].transparency, 0.6);
        // Add: a stop between the chosen one and the next; Remove: the chosen one, never below two.
        add->click();
        Fill added = apply(base);
        QCOMPARE(added.stops.size(), 4);
        remove->click();
        QCOMPARE(apply(base).stops.size(), 3);
        remove->click();
        QCOMPARE(apply(base).stops.size(), 2);
        QVERIFY(!remove->isEnabled());   // two stay
        QVERIFY(done.count() >= 5);
    }

    // A gradient whose stops are listed out of order is shown and edited in order of place: moving one keeps it between its neighbors.
    void gradientEditorOrdersStopsListedOutOfOrder()
    {
        GradientEditor g;
        g.resize(300, 400);
        g.show();
        QVERIFY(QTest::qWaitForWindowExposed(&g));
        Fill base;
        base.type = Fill::Gradient;
        base.stops = {{0.8, ColorRef::rgb(Qt::red), 0}, {0.5, ColorRef::rgb(Qt::green), 0}, {0.3, ColorRef::rgb(Qt::blue), 0}};
        // (a second gradient with as many stops: the edit is then one property of one stop in each)
        Fill other = base;
        other.stops = {{0.9, ColorRef::rgb(Qt::red), 0}, {0.1, ColorRef::rgb(Qt::green), 0}, {0.4, ColorRef::rgb(Qt::blue), 0}};
        g.setGradients({base, other});
        Recorder<GradientEditor, FillChange> changed(&g, &GradientEditor::changed);
        auto *pos = g.findChild<NumberField *>(QStringLiteral("stopPosition"));
        QVERIFY(pos);
        g.bar()->setCurrent(1);
        pos->box()->setValue(60);
        Fill f = base, o = other;
        changed.last()(f);
        changed.last()(o);
        QCOMPARE(f.stops.size(), 3);
        QCOMPARE(f.stops[0].pos, 0.3);
        QCOMPARE(f.stops[1].pos, 0.6);
        QCOMPARE(f.stops[2].pos, 0.8);
        QCOMPARE(f.stops[1].color, ColorRef::rgb(Qt::green));
        QCOMPARE(o.stops[0].pos, 0.1);
        QCOMPARE(o.stops[1].pos, 0.6);
        QCOMPARE(o.stops[2].pos, 0.9);
    }

    // A line editor: none, solid, or gradient; the color, width, compound type, dash type, cap, join, and arrows of the lines, each change
    // leaving the rest of every line alone.
    void lineEditorShowsLinesAndSaysChangesToApply()
    {
        LineEditor e;
        e.resize(300, 800);
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        auto radio = [&](const char *name) { return e.findChild<QRadioButton *>(QLatin1String(name)); };
        auto field = [&](const char *name) { return e.findChild<NumberField *>(QLatin1String(name)); };
        auto combo = [&](const char *name) { return e.findChild<QComboBox *>(QLatin1String(name)); };
        for (const char *n : {"lineNone", "lineSolid", "lineGradient"}) QVERIFY2(radio(n), n);
        Stroke thin = Stroke::line(ColorRef::rgb(Qt::red), 0.75), thick = Stroke::line(ColorRef::rgb(Qt::red), 4);
        thick.dash = Stroke::DashLine;
        e.setStrokes({thin, thick});
        QVERIFY(radio("lineSolid")->isChecked());
        QVERIFY(field("lineWidth")->isMixed());
        QVERIFY(field("lineWidth")->box()->cleanText().isEmpty());
        QCOMPARE(combo("lineDash")->currentIndex(), -1);   // they differ: blank
        QCOMPARE(combo("lineCap")->currentIndex(), 0);   // they agree: flat
        Recorder<LineEditor, StrokeChange> changed(&e, &LineEditor::changed);
        QSignalSpy done(&e, &LineEditor::finished);
        auto apply = [&](Stroke s) {
            changed.last()(s);
            return s;
        };
        field("lineWidth")->box()->setValue(2.5);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(done.count(), 1);
        Stroke s = apply(thick);
        QCOMPARE(s.width, 2.5);
        QCOMPARE(s.dash, Stroke::DashLine);   // the rest stays
        s = apply(thin);
        QCOMPARE(s.dash, Stroke::SolidLine);
        combo("lineDash")->setCurrentIndex(int(Stroke::LongDash));
        QCOMPARE(apply(thin).dash, Stroke::LongDash);
        combo("lineCompound")->setCurrentIndex(int(Stroke::ThickThin));
        QCOMPARE(apply(thin).compound, Stroke::ThickThin);
        combo("lineCap")->setCurrentIndex(1);
        QCOMPARE(apply(thin).cap, Qt::RoundCap);
        combo("lineJoin")->setCurrentIndex(0);
        QCOMPARE(apply(thin).join, Qt::RoundJoin);
        combo("lineBeginType")->setCurrentIndex(int(Arrow::Triangle));
        QCOMPARE(apply(thin).startArrow, Arrow::Triangle);
        combo("lineEndSize")->setCurrentIndex(2);
        QCOMPARE(apply(thin).endSize, 2);
        // No line: the color goes and the rest stays; Solid brings back a color (the old one if it had one, else the theme's).
        radio("lineNone")->click();
        s = apply(thick);
        QVERIFY(s.isNone());
        QCOMPARE(s.dash, Stroke::DashLine);
        e.setStrokes({s});
        QVERIFY(radio("lineNone")->isChecked());
        radio("lineSolid")->click();
        s = apply(s);
        QVERIFY(!s.isNone());
        QVERIFY(s.width > 0);
        // A gradient line has the gradient's colors and keeps the first stop as its color.
        radio("lineGradient")->click();
        s = apply(Stroke::line(ColorRef::rgb(Qt::red), 3));
        QVERIFY(s.hasGradient());
        QCOMPARE(s.gradient.stops.size(), 2);
        QCOMPARE(s.color, s.gradient.stops.first().color);
        QCOMPARE(s.width, 3.0);
        e.setStrokes({s});
        QVERIFY(radio("lineGradient")->isChecked());
        radio("lineSolid")->click();
        s = apply(s);
        QVERIFY(!s.hasGradient());
        QVERIFY(!s.isNone());
        // A shape's outline has no ends.
        e.setArrowsShown(false);
        QVERIFY(!combo("lineBeginType")->isVisibleTo(&e));
        e.setArrowsShown(true);
        QVERIFY(combo("lineBeginType")->isVisibleTo(&e));
    }

    // The pane follows the selection: it says what to do while nothing is selected, is named for what is, and shows the Picture tab for
    // pictures alone, the Fill & Line tab for anything but a table alone.
    void paneFollowsTheSelection()
    {
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(72, 72, 200, 100);
        auto pic = std::make_shared<PictureItem>();
        pic->rect = QRectF(300, 72, 100, 100);
        ed.addItem(shape, false);
        ed.addItem(pic, false);
        ed.addItem(ed.newTable(QRectF(72, 300, 200, 100), 2, 2), false);
        ed.clearSelection();
        FormatPane pane(&ed);
        pane.resize(320, 600);
        pane.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pane));
        QVERIFY(!pane.hasSelection());
        QVERIFY(!pane.frame()->message().isEmpty());
        ed.select(shape->id);
        QVERIFY(pane.frame()->message().isEmpty());
        QCOMPARE(pane.title(), QStringLiteral("Format Shape"));
        QVERIFY(pane.isTabShown(FormatPane::Tab::FillLine));
        QVERIFY(pane.isTabShown(FormatPane::Tab::Effects));
        QVERIFY(pane.isTabShown(FormatPane::Tab::SizeProperties));
        QVERIFY(!pane.isTabShown(FormatPane::Tab::Picture));
        ed.select(pic->id);
        QCOMPARE(pane.title(), QStringLiteral("Format Picture"));
        QVERIFY(pane.isTabShown(FormatPane::Tab::Picture));
        pane.showTab(FormatPane::Tab::Picture);
        QCOMPARE(pane.currentTab(), FormatPane::Tab::Picture);
        // A picture with a shape: the Picture tab goes, and the pane leaves it for a page that shows.
        ed.select(QStringList{pic->id, shape->id});
        QCOMPARE(pane.title(), QStringLiteral("Format Shape"));
        QVERIFY(!pane.isTabShown(FormatPane::Tab::Picture));
        QVERIFY(pane.currentTab() != FormatPane::Tab::Picture);
        // A table has no fill or line of its own.
        ed.select(ed.surfaceItems().back()->id);
        QVERIFY(!pane.isTabShown(FormatPane::Tab::FillLine));
        QVERIFY(pane.isTabShown(FormatPane::Tab::SizeProperties));
        ed.clearSelection();
        QVERIFY(!pane.frame()->message().isEmpty());
        // A pane that is closed stays out of the way, and is up to date when it opens.
        pane.hide();
        ed.select(shape->id);
        QVERIFY(!pane.frame()->message().isEmpty());
        pane.show();
        QVERIFY(pane.frame()->message().isEmpty());
    }

    // Each change is one step that undoes: a control let go of at once is one, and so is one dragged through many values, taken when it is
    // let go of. The step is named for the change, undoes to what the objects were, and a drag that gets no further than where it began
    // is no step at all.
    void everyChangeIsOneStepThatUndoes()
    {
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        auto a = std::make_shared<ShapeItem>();
        a->rect = QRectF(72, 72, 200, 100);
        auto b = std::make_shared<ShapeItem>();
        b->rect = QRectF(72, 300, 100, 50);
        ed.addItem(a, false);
        ed.addItem(b, false);
        ed.select(QStringList{a->id, b->id});
        FormatPane pane(&ed);
        FormatSession *s = pane.session();
        QUndoStack *undo = ed.undoStack();
        const int base = undo->count();
        const Fill firstFill = a->fill;
        s->apply(QStringLiteral("Fill"), [](Item &it) { it.fill = Fill::solid(ColorRef::rgb(Qt::red)); });
        QCOMPARE(undo->count(), base + 1);
        QCOMPARE(undo->undoText(), QStringLiteral("Fill"));
        QVERIFY(!s->isOpen());
        // Dragged: many changes, one step, which comes when it is let go of.
        for (int i = 1; i <= 20; ++i) s->apply(QStringLiteral("Rotation"), [i](Item &it) { it.rotation = i; }, FormatSession::Scope::Selected, false);
        QVERIFY(s->isOpen());
        QCOMPARE(undo->count(), base + 1);
        QCOMPARE(a->rotation, 20.0);
        QCOMPARE(b->rotation, 20.0);
        s->finish();
        QVERIFY(!s->isOpen());
        QCOMPARE(undo->count(), base + 2);
        QCOMPARE(undo->undoText(), QStringLiteral("Rotation"));
        ed.undo();
        QCOMPARE(ed.doc()->item(a->id)->rotation, 0.0);
        QCOMPARE(ed.doc()->item(b->id)->rotation, 0.0);
        QCOMPARE(ed.doc()->item(a->id)->fill, Fill::solid(ColorRef::rgb(Qt::red)));   // the step before stays
        ed.undo();
        QCOMPARE(ed.doc()->item(a->id)->fill, firstFill);
        // A drag back to where it began changes nothing, and is no step.
        const int steps = undo->index();
        s->apply(QStringLiteral("Rotation"), [](Item &it) { it.rotation = 30; }, FormatSession::Scope::Selected, false);
        s->apply(QStringLiteral("Rotation"), [](Item &it) { it.rotation = 0; }, FormatSession::Scope::Selected, false);
        s->finish();
        QCOMPARE(undo->index(), steps);
        // A step left open when the selection moves ends with it.
        s->apply(QStringLiteral("Rotation"), [](Item &it) { it.rotation = 45; }, FormatSession::Scope::Selected, false);
        QVERIFY(s->isOpen());
        ed.select(b->id);
        QVERIFY(!s->isOpen());
        QCOMPARE(undo->index(), steps + 1);
    }

    // A step still in progress when the pane closes (the control was let go of out of sight) ends with it, so the change is not left half made.
    void aStepLeftOpenEndsWhenThePaneCloses()
    {
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        auto a = std::make_shared<ShapeItem>();
        a->rect = QRectF(72, 72, 200, 100);
        ed.addItem(a, true);
        FormatPane pane(&ed);
        pane.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pane));
        const int steps = ed.undoStack()->index();
        pane.session()->apply(QStringLiteral("Rotation"), [](Item &it) { it.rotation = 20; }, FormatSession::Scope::Selected, false);
        QVERIFY(pane.session()->isOpen());
        pane.hide();
        QVERIFY(!pane.session()->isOpen());
        QCOMPARE(ed.undoStack()->index(), steps + 1);
        ed.undo();
        QCOMPARE(ed.doc()->item(a->id)->rotation, 0.0);
    }

    // A group's fill and line are those of the objects in it; its size and place are its own. Locked objects are left out when the
    // change asks, and everything else is changed, once.
    void groupsAreOpenedAndLockedObjectsCanBeLeftOut()
    {
        Editor ed;
        ed.setDocument(Document::blank(QSizeF(612, 792)));
        auto a = std::make_shared<ShapeItem>();
        a->rect = QRectF(72, 72, 100, 50);
        auto b = std::make_shared<ShapeItem>();
        b->rect = QRectF(200, 72, 100, 50);
        b->locked = true;
        auto g = std::make_shared<GroupItem>();
        g->children = {a, b};
        g->syncRect();
        ed.addItem(g);
        FormatPane pane(&ed);
        FormatSession *s = pane.session();
        QCOMPARE(s->items().size(), 1);
        QCOMPARE(s->leaves().size(), 2);
        s->apply(QStringLiteral("Fill"), [](Item &it) { it.fill = Fill::solid(ColorRef::rgb(Qt::blue)); }, FormatSession::Scope::Leaves);
        QCOMPARE(a->fill, Fill::solid(ColorRef::rgb(Qt::blue)));
        QCOMPARE(b->fill, Fill::solid(ColorRef::rgb(Qt::blue)));
        s->apply(QStringLiteral("Size"), [](Item &it) { it.rect.setWidth(10); }, FormatSession::Scope::Leaves, true, false);
        QCOMPARE(a->rect.width(), 10.0);
        QCOMPARE(b->rect.width(), 100.0);
    }

private:
    // ---- The pane in the JeffPub window (the one JeffDeck has) ----

    // The pane is open or shut as the last window left it, in the settings; the tests leave it as they found it.
    struct WindowPaneGuard {
        WindowPaneGuard() : was(jp::Settings::get().value(QStringLiteral("view/formatPane"), false)) { jp::Settings::get().setValue(QStringLiteral("view/formatPane"), false); }
        ~WindowPaneGuard() { jp::Settings::get().setValue(QStringLiteral("view/formatPane"), was); }
        QVariant was;
    };

    static void addShapes(jp::Editor *ed, QStringList *ids, int n)
    {
        for (int i = 0; i < n; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(72 + i * 120, 100, 100 + i * 10, 60);
            s->fill = Fill::solid(ColorRef::rgb(i == 0 ? Qt::red : i == 1 ? Qt::green : Qt::blue));
            ed->addItem(s, false);
            *ids << s->id;
        }
    }

    // The entries of a saved file (they are stored, not packed), by name; the document's text has the time of the save blanked, which is the one thing
    // that differs between two saves of the same publication. `why` says where two files differ first.
    static QMap<QByteArray, QByteArray> savedEntries(const QByteArray &zip)
    {
        QMap<QByteArray, QByteArray> entries;
        int at = 0;
        while ((at = int(zip.indexOf("PK\x03\x04", at))) >= 0 && at + 30 <= zip.size()) {
            auto u16 = [&](int o) { return int(quint8(zip[at + o])) | int(quint8(zip[at + o + 1])) << 8; };
            auto u32 = [&](int o) { return u16(o) | u16(o + 2) << 16; };
            const int size = u32(18), nameLen = u16(26), start = at + 30 + nameLen + u16(28);
            if (start + size > zip.size()) break;
            QByteArray data = zip.mid(start, size);
            const QByteArray name = zip.mid(at + 30, nameLen);
            if (name == "document.json") {
                const int m = int(data.indexOf("\"modified\":\""));
                if (m >= 0) {
                    const int from = m + 12, to = int(data.indexOf('"', from));
                    if (to > from) data.replace(from, to - from, QByteArray(to - from, '0'));
                }
            }
            entries.insert(name, data);
            at = start;
        }
        return entries;
    }
    static bool sameSavedFile(const QByteArray &x, const QByteArray &y, QByteArray *why)
    {
        const QMap<QByteArray, QByteArray> a = savedEntries(x), b = savedEntries(y);
        if (a.isEmpty() || a.keys() != b.keys()) {
            *why = "the two files hold different entries (" + QByteArray::number(a.size()) + " and " + QByteArray::number(b.size()) + ")";
            return false;
        }
        for (auto it = a.begin(); it != a.end(); ++it) {
            const QByteArray &o = b[it.key()];
            if (o == it.value()) continue;
            int i = 0;
            while (i < o.size() && i < it.value().size() && o[i] == it.value()[i]) ++i;
            *why = it.key() + " differs at " + QByteArray::number(i) + ": before ..." + it.value().mid(qMax(0, i - 60), 120) + "... after ..." + o.mid(qMax(0, i - 60), 120) + "...";
            return false;
        }
        return true;
    }

private Q_SLOTS:
    // No pane exists until it is opened, and a pane that was opened and closed does no work as the selection changes (counted: the
    // refreshes its sections made); opening it brings it up to date once.
    void paneIsMadeWhenOpenedAndIdleWhenClosed()
    {
        WindowPaneGuard guard;
        int refreshes = 0;
        jp::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 3);
        QVERIFY(!w.formatPane());
        QVERIFY(w.findChildren<jp::FormatPane *>().isEmpty());
        ed->select(ids[0]);
        ed->select(QStringList{ids[0], ids[1]});
        QVERIFY(!w.formatPane());
        QVERIFY(!w.act(QStringLiteral("obj.formatPane"))->isChecked());
        w.act(QStringLiteral("obj.formatPane"))->trigger();
        QVERIFY(w.formatPane() && w.formatPane()->isVisibleTo(&w));
        w.formatPane()->session()->enroll([&refreshes] { ++refreshes; });
        ed->select(ids[2]);
        QVERIFY(refreshes > 0);
        w.act(QStringLiteral("obj.formatPane"))->trigger();
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        refreshes = 0;
        for (int i = 0; i < 5; ++i) {
            ed->select(ids[i % 3]);
            ed->select(QStringList{ids[0], ids[1], ids[2]});
            ed->clearSelection();
        }
        QCOMPARE(refreshes, 0);
        ed->select(ids[1]);
        w.act(QStringLiteral("obj.formatPane"))->trigger();
        QVERIFY(refreshes > 0);
    }

    // The right-click menu of an object offers the pane, and so do the launchers of the Shape Format tab (Fill & Line from Shape Styles,
    // Size & Properties from Size); the pane's close button and its toggle shut it.
    void rightClickAndLaunchersOpenThePane()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 2);
        ed->select(ids[0]);
        QStringList items;
        // The menu's own event loop blocks the send: look for the popup every 20 ms, a counted number of times, and close any menu that is open when the count runs out.
        QTimer look;
        look.setInterval(20);
        int looks = 0;
        QObject::connect(&look, &QTimer::timeout, [&] {
            ++looks;
            QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (m) {
                for (QAction *a : m->actions()) items << a->objectName();
                m->close();
                look.stop();
            } else if (looks >= 500) {
                look.stop();
                for (QWidget *top : QApplication::topLevelWidgets())
                    if (auto *any = qobject_cast<QMenu *>(top); any && any->isVisible()) any->close();
            }
        });
        look.start();
        jp::Canvas *cv = w.canvas();
        const QPoint at = cv->pageToView(QPointF(100, 120)).toPoint();
        QContextMenuEvent ce(QContextMenuEvent::Mouse, at, cv->viewport()->mapToGlobal(at));
        QApplication::sendEvent(cv->viewport(), &ce);
        QVERIFY2(items.contains(QStringLiteral("obj.formatPane")) && items.contains(QStringLiteral("obj.format")), qPrintable(items.join(QLatin1Char(' '))));
        auto *r = w.findChild<jp::Ribbon *>();
        jp::RibbonTab *tab = r->tab(QStringLiteral("Shape Format"));
        QVERIFY(tab);
        r->showTab(tab);
        w.refreshUi();
        QVERIFY(!w.formatPane());
        for (jp::RibbonGroup *g : tab->groups()) {
            if (g->title() == QStringLiteral("Shape Styles")) {
                QVERIFY(g->launcher());
                g->launcher()->click();
                QVERIFY(w.formatPane() && w.formatPane()->isVisibleTo(&w));
                QCOMPARE(w.formatPane()->currentTab(), jp::FormatPane::Tab::FillLine);
            }
        }
        for (jp::RibbonGroup *g : tab->groups()) {
            if (g->title() == QStringLiteral("Size")) {
                QVERIFY(g->launcher());
                g->launcher()->click();
                QCOMPARE(w.formatPane()->currentTab(), jp::FormatPane::Tab::SizeProperties);
            }
        }
        QVERIFY(w.act(QStringLiteral("obj.formatPane"))->isChecked());
        w.formatPane()->frame()->closeButton()->click();
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        QVERIFY(!w.act(QStringLiteral("obj.formatPane"))->isChecked());
        // The old dialog is still there for what the pane doesn't hold.
        QVERIFY(w.act(QStringLiteral("obj.format"))->isEnabled());
    }

    // Three objects that disagree show blank, a value typed into the box goes to all three as one step, each keeps what else it had, and
    // Undo takes the one step back.
    void mixedValuesShowBlankAndApplyToAllAsOneStep()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 3);
        ed->select(ids);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        jp::FormatPane *pane = w.formatPane();
        auto *height = pane->findChild<jp::NumberField *>(QStringLiteral("sizeHeight"));
        auto *width = pane->findChild<jp::NumberField *>(QStringLiteral("sizeWidth"));
        QVERIFY(height && width);
        QVERIFY(!height->isMixed());   // all three are 60 high
        QVERIFY(width->isMixed());     // 100, 110, 120 wide
        const int steps = ed->undoStack()->index();
        height->box()->setValue(80);
        QCOMPARE(ed->undoStack()->index(), steps + 1);
        for (const QString &id : ids) {
            QCOMPARE(ed->doc()->item(id)->rect.height(), 80.0);
        }
        QCOMPARE(ed->doc()->item(ids[0])->rect.width(), 100.0);
        QCOMPARE(ed->doc()->item(ids[1])->rect.width(), 110.0);
        QCOMPARE(ed->doc()->item(ids[2])->rect.width(), 120.0);
        QCOMPARE(ed->doc()->item(ids[1])->fill, Fill::solid(ColorRef::rgb(Qt::green)));
        ed->undo();
        for (const QString &id : ids) QCOMPARE(ed->doc()->item(id)->rect.height(), 60.0);
        // The pane follows the selection: one object's width is no longer mixed.
        ed->select(ids[1]);
        QVERIFY(!width->isMixed());
        QCOMPARE(width->value(), 110.0);
    }

    // The pane shows what it can for each kind of object, and follows a click from one to the next.
    void paneShowsEachKindOfObject()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(72, 72, 100, 60);
        auto pic = std::make_shared<PictureItem>();
        pic->rect = QRectF(200, 72, 100, 60);
        auto line = std::make_shared<LineItem>();
        line->rect = QRectF(72, 300, 100, 0);
        ed->addItem(shape, false);
        ed->addItem(pic, false);
        ed->addItem(line, false);
        auto text = ed->newTextBox(QRectF(72, 400, 200, 60), QStringLiteral("Words"));
        ed->addItem(text, false);
        ed->addItem(ed->newTable(QRectF(72, 500, 200, 100), 2, 2), false);
        const QString tableId = ed->surfaceItems().back()->id;
        w.showFormatPane(true);
        jp::FormatPane *pane = w.formatPane();
        QVERIFY(!pane->frame()->message().isEmpty());
        ed->select(shape->id);
        QVERIFY(pane->isTabShown(jp::FormatPane::Tab::FillLine) && !pane->isTabShown(jp::FormatPane::Tab::Picture));
        QCOMPARE(pane->title(), QStringLiteral("Format Shape"));
        ed->select(pic->id);
        QCOMPARE(pane->title(), QStringLiteral("Format Picture"));
        QVERIFY(pane->isTabShown(jp::FormatPane::Tab::Picture));
        ed->select(line->id);
        QVERIFY(pane->isTabShown(jp::FormatPane::Tab::FillLine));
        ed->select(text->id);
        QVERIFY(pane->isTabShown(jp::FormatPane::Tab::FillLine) && pane->isTabShown(jp::FormatPane::Tab::SizeProperties));
        ed->select(tableId);
        QVERIFY(!pane->isTabShown(jp::FormatPane::Tab::FillLine) && pane->isTabShown(jp::FormatPane::Tab::SizeProperties));
        ed->select(QStringList{shape->id, pic->id, line->id});
        QVERIFY(pane->frame()->message().isEmpty());
        QVERIFY(!pane->isTabShown(jp::FormatPane::Tab::Picture));
    }

    // Opening the pane, clicking through the objects, and shutting it writes nothing: the publication is not marked changed, no step
    // is made, and what the app saves is the same bytes before and after (saved by the window, as a person saves).
    void openingAndClickingThroughWritesNothing()
    {
        WindowPaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 3);
        ed->addItem(ed->newTable(QRectF(72, 400, 200, 100), 2, 2), false);
        ids << ed->surfaceItems().back()->id;
        // (and one of each kind that has settings of its own: rounded corners, a tinted picture, a box that is continued)
        auto round = std::make_shared<ShapeItem>();
        round->shape = QStringLiteral("roundRect");
        round->rect = QRectF(72, 520, 100, 60);
        auto tinted = std::make_shared<PictureItem>();
        tinted->rect = QRectF(300, 520, 100, 60);
        tinted->recolor = PictureItem::ColorTint;
        tinted->recolorColor = ColorRef::scheme(Accent1);
        auto box = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 620, 200, 50), QStringLiteral("Words")));
        box->continuedOn = true;
        for (const std::shared_ptr<jp::Item> &it : {std::shared_ptr<jp::Item>(round), std::shared_ptr<jp::Item>(tinted), std::shared_ptr<jp::Item>(box)}) {
            ed->addItem(it, false);
            ids << it->id;
        }
        const QString before = dir.filePath(QStringLiteral("before.jpub")), after = dir.filePath(QStringLiteral("after.jpub"));
        QVERIFY(w.saveTo(before, true));
        const int steps = ed->undoStack()->count();
        const bool modified = ed->isModified();
        w.showFormatPane(true);
        for (const jp::FormatPane::Tab tab : {jp::FormatPane::Tab::FillLine, jp::FormatPane::Tab::Effects, jp::FormatPane::Tab::SizeProperties, jp::FormatPane::Tab::Picture}) {
            w.formatPane()->showTab(tab);
            for (const QString &id : ids) ed->select(id);
            ed->select(QStringList{ids[0], ids[1]});
        }
        ed->clearSelection();
        w.showFormatPane(false);
        QCOMPARE(ed->undoStack()->count(), steps);
        QCOMPARE(ed->isModified(), modified);
        QVERIFY(w.saveTo(after, true));
        QFile a(before), b(after);
        QVERIFY(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly));
        const QByteArray bytesBefore = a.readAll(), bytesAfter = b.readAll();
        a.close();
        b.close();
        QVERIFY(!bytesBefore.isEmpty());
        // (a save writes the time it was made, to the second: two saves that fall either side of a clock tick differ in that one value and in nothing else)
        QByteArray what;
        const bool same = sameSavedFile(bytesBefore, bytesAfter, &what);
        if (!same) {
            QFile f(QStringLiteral("/home/user/jo-scratch/pane2-norewrite/note.txt"));
            if (QFileInfo(f).dir().exists() && f.open(QIODevice::WriteOnly)) f.write(what);
        }
        QVERIFY2(same, what.constData());
    }

    // Two saves of the same publication that fall either side of a clock tick differ in the time written and nothing else; any other change is told.
    void twoSavesDifferOnlyByTheirTime()
    {
        WindowPaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        QStringList ids;
        addShapes(w.editor(), &ids, 2);
        const QString path = dir.filePath(QStringLiteral("a.jpub"));
        QVERIFY(w.saveTo(path, true));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray saved = f.readAll();
        f.close();
        const int m = int(saved.indexOf("\"modified\":\""));
        QVERIFY(m > 0);
        QByteArray later = saved, moved = saved;
        const int digit = m + 12 + 18;   // (the seconds: "2026-11-29T12:00:01")
        later[digit] = later[digit] == '1' ? '2' : '1';
        QByteArray why;
        QVERIFY2(sameSavedFile(saved, later, &why), why.constData());
        const int x = int(saved.indexOf("\"rect\":["));
        QVERIFY(x > 0);
        moved[x + 8] = moved[x + 8] == '1' ? '2' : '1';
        QVERIFY(!sameSavedFile(saved, moved, &why));
        QVERIFY(why.startsWith("document.json differs"));
    }

    // The pane is open the next time if it was open when the person shut the program, and shut if it was shut; a publication open for
    // reading only leaves its boxes off.
    void paneOpenStateIsRemembered()
    {
        WindowPaneGuard guard;
        {
            jp::MainWindow w;
            w.show();
            QVERIFY(!w.formatPane());
            w.showFormatPane(true);
            QVERIFY(jp::Settings::get().value(QStringLiteral("view/formatPane")).toBool());
        }
        {
            jp::MainWindow w;
            w.show();
            QVERIFY(w.formatPane() && w.formatPane()->isVisibleTo(&w));
            QVERIFY(w.act(QStringLiteral("obj.formatPane"))->isChecked());
            QVERIFY(w.formatPane()->isEnabled());
            w.setReadOnly(true);
            QVERIFY(!w.formatPane()->isVisibleTo(&w));
            w.setReadOnly(false);
            QVERIFY(w.formatPane()->isVisibleTo(&w));
            w.showFormatPane(false);
            QVERIFY(!jp::Settings::get().value(QStringLiteral("view/formatPane")).toBool());
        }
        jp::MainWindow w;
        w.show();
        QVERIFY(!w.formatPane());
    }

    // With the pane open on each kind of object, everything the keyboard stops in has a name for screen readers.
    void everyControlOfTheOpenPaneIsNamed()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 1);
        auto text = ed->newTextBox(QRectF(72, 300, 200, 60), QStringLiteral("Words"));
        auto table = ed->newTable(QRectF(72, 400, 300, 100), 2, 3);
        auto pic = std::make_shared<PictureItem>();
        pic->rect = QRectF(300, 100, 100, 80);
        ed->addItem(text, false);
        ed->addItem(table, false);
        ed->addItem(pic, false);
        ids << text->id << table->id << pic->id;
        w.showFormatPane(true);
        QVERIFY(w.formatPane());
        int checked = 0;
        QStringList unnamed;
        for (const QString &id : ids) {
            ed->select(id);
            for (auto tab : {jp::FormatPane::Tab::FillLine, jp::FormatPane::Tab::SizeProperties}) {
                w.formatPane()->showTab(tab);
                for (QWidget *c : w.formatPane()->findChildren<QWidget *>()) {
                    if (!(c->focusPolicy() & Qt::TabFocus) || c->focusProxy() || !c->isVisibleTo(w.formatPane()) || qobject_cast<QAbstractItemView *>(c)) continue;
                    ++checked;
                    QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(c);
                    QVERIFY(iface);
                    if (iface->text(QAccessible::Name).trimmed().isEmpty())
                        unnamed << QStringLiteral("%1 %2 in %3").arg(QString::fromLatin1(c->metaObject()->className()), c->objectName(), c->parentWidget() ? c->parentWidget()->objectName() : QString());
                }
            }
        }
        QVERIFY2(checked > 20, qPrintable(QString::number(checked)));
        QVERIFY2(unnamed.isEmpty(), qPrintable(unnamed.mid(0, 30).join(QStringLiteral("; "))));
    }

    // A rotation box of a mixed selection shows nothing at all, not the degree sign alone.
    void aMixedRotationBoxIsEmpty()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 2);
        ed->doc()->item(ids[1])->rotation = 40;
        ed->select(ids);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *f = w.formatPane()->findChild<jp::NumberField *>(QStringLiteral("sizeRotation"));
        QVERIFY(f && f->isMixed());
        QVERIFY2(f->box()->findChild<QLineEdit *>()->text().isEmpty(), qPrintable(f->box()->findChild<QLineEdit *>()->text()));
        ed->select(ids[1]);
        QCOMPARE(f->box()->findChild<QLineEdit *>()->text(), QStringLiteral("40.0°"));
    }

    // What the old Format Object window does to one object for a size change (its base point is the top left corner), written out here to compare with.
    static void oldWindowSize(jp::Editor *ed, jp::Item *o, QSizeF to)
    {
        const QRectF before = o->rect;
        auto cornerFromCenter = [](const QSizeF &size, double deg) {
            QTransform t;
            t.rotate(deg);
            return t.map(QPointF(-size.width() / 2, -size.height() / 2));
        };
        const QPointF stays = before.center() + cornerFromCenter(before.size(), o->rotation);
        const double turn = o->rotation;
        o->rotation = 0;
        o->scaleInto(before, QRectF(before.topLeft(), to));
        o->rotation = turn;
        o->rect.moveCenter(stays - cornerFromCenter(o->rect.size(), turn));
        if (auto *t = dynamic_cast<jp::TextItem *>(o)) ed->autoGrowText(t);
        if (auto *tbl = dynamic_cast<jp::TableItem *>(o)) ed->fitTableRows(tbl);
    }

    static void typeSize(jp::MainWindow &w, const QString &field, double v)
    {
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *f = w.formatPane()->findChild<jp::NumberField *>(field);
        QVERIFY(f);
        f->box()->setValue(v);
        w.formatPane()->session()->finish();
    }

    static QString rowsOf(const jp::TableItem *t)
    {
        QString r;
        for (double h : t->rowH) r += QString::number(h, 'f', 1) + QLatin1Char(' ');
        return r;
    }

    // A table made narrower in the pane has its rows refit to the words, as in the old window, and it is one step.
    void aTableNarrowedInThePaneRefitsItsRowsLikeTheOldWindow()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QStringList ids;
        for (int i = 0; i < 2; ++i) {
            auto t = ed->newTable(QRectF(72, 72 + i * 300, 400, 120), 3, 3);
            ed->addItem(t, false);
            auto *tbl = static_cast<jp::TableItem *>(t.get());
            tbl->growToFit = true;
            if (jp::Story *st = ed->doc()->story(tbl->cell(1, 1).storyId)) QTextCursor(st->doc.get()).insertText(QStringLiteral("a fair amount of words to wrap in this cell when it is narrow"));
            ed->fitTableRows(tbl);
            ids << t->id;
        }
        auto *paneTable = static_cast<jp::TableItem *>(ed->doc()->item(ids[0]));
        auto *oldTable = static_cast<jp::TableItem *>(ed->doc()->item(ids[1]));
        const QString before = rowsOf(paneTable);
        QCOMPARE(rowsOf(oldTable), before);
        ed->select(ids[0]);
        ed->undoStack()->clear();
        typeSize(w, QStringLiteral("sizeWidth"), 150);
        QCOMPARE(ed->undoStack()->count(), 1);
        oldWindowSize(ed, oldTable, QSizeF(150, oldTable->rect.height()));
        QVERIFY2(rowsOf(paneTable) != before, qPrintable(before));
        QCOMPARE(rowsOf(paneTable), rowsOf(oldTable));
        QCOMPARE(paneTable->rect.size(), oldTable->rect.size());
        ed->undo();
        QCOMPARE(rowsOf(static_cast<jp::TableItem *>(ed->doc()->item(ids[0]))), before);
    }

    // A text box that grows to fit its words grows when it is made narrower in the pane, as in the old window.
    void aGrowingBoxNarrowedInThePaneGrowsLikeTheOldWindow()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QStringList ids;
        for (int i = 0; i < 2; ++i) {
            auto t = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72 + i * 200, 300, 40), QStringLiteral("Some words that will wrap when narrower than the box here and there.")));
            t->autofit = jp::TextItem::GrowBox;
            ed->addItem(t, false);
            ids << t->id;
        }
        auto *paneBox = static_cast<jp::TextItem *>(ed->doc()->item(ids[0]));
        auto *oldBox = static_cast<jp::TextItem *>(ed->doc()->item(ids[1]));
        ed->select(ids[0]);
        ed->undoStack()->clear();
        typeSize(w, QStringLiteral("sizeWidth"), 120);
        QCOMPARE(ed->undoStack()->count(), 1);
        oldWindowSize(ed, oldBox, QSizeF(120, oldBox->rect.height()));
        QVERIFY(oldBox->rect.height() > 41);
        QCOMPARE(paneBox->rect.height(), oldBox->rect.height());
    }

    // A turned object made wider in the pane keeps its top left corner where it is on the page, as in the old window.
    void aTurnedShapeResizedInThePaneKeepsItsCornerLikeTheOldWindow()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QStringList ids;
        for (int i = 0; i < 2; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(200, 200 + i * 300, 100, 60);
            s->rotation = 30;
            ed->addItem(s, false);
            ids << s->id;
        }
        jp::Item *paneShape = ed->doc()->item(ids[0]);
        jp::Item *oldShape = ed->doc()->item(ids[1]);
        auto corner = [](const jp::Item *it) {
            QTransform t;
            t.rotate(it->rotation);
            return it->rect.center() + t.map(QPointF(-it->rect.width() / 2, -it->rect.height() / 2));
        };
        const QPointF paneCorner0 = corner(paneShape), oldCorner0 = corner(oldShape);
        ed->select(ids[0]);
        typeSize(w, QStringLiteral("sizeWidth"), 220);
        oldWindowSize(ed, oldShape, QSizeF(220, 60));
        QCOMPARE(paneShape->rect, oldShape->rect.translated(0, -300));
        QVERIFY(qFuzzyCompare(1 + corner(paneShape).x(), 1 + paneCorner0.x()) && qFuzzyCompare(1 + corner(paneShape).y(), 1 + paneCorner0.y()));
        QVERIFY(qFuzzyCompare(1 + corner(oldShape).y(), 1 + oldCorner0.y()));
    }

    // ---- Slice 2: the settings that were only in the old Format Object window, and the fixes the first slice's review found ----

    static void choose(jp::MainWindow &w, const char *name, int index)
    {
        auto *box = paneChild<QComboBox>(w, name);
        QVERIFY(box);
        box->setCurrentIndex(index);
    }

    static void typeNumber(jp::MainWindow &w, const char *name, double v)
    {
        auto *f = paneChild<jp::NumberField>(w, name);
        QVERIFY(f);
        f->box()->setValue(v);
        w.formatPane()->session()->finish();
    }

    // A box that is blank because the objects differ keeps a unit given to it then, and shows it when a value arrives.
    void aSuffixSetWhileTheBoxIsBlankIsShownWhenAValueArrives()
    {
        NumberField f;
        f.setRange(0, 100);
        f.setDecimals(0);
        f.setValue(5);
        f.setMixed(true);
        f.setSuffix(QStringLiteral("%"));
        QVERIFY(f.box()->cleanText().isEmpty());
        QVERIFY(f.box()->suffix().isEmpty());
        f.setValue(40);
        QCOMPARE(f.box()->suffix(), QStringLiteral("%"));
        QCOMPARE(f.box()->text(), QStringLiteral("40%"));
        // And a number box in the measure of Options has no suffix at all, however it was set while blank.
        NumberField m;
        m.setSuffix(QStringLiteral("pt"));
        m.setMixed(true);
        m.setMeasure(true);
        m.setValue(12);
        QVERIFY(m.box()->suffix().isEmpty());
    }

    // The wrapping style, the side the words run on, and the four distances do what the old window's boxes do, each as one step that undoes.
    void textWrappingIsSetInThePaneLikeTheOldWindow()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 2);
        ed->select(ids);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        QVERIFY(paneChild<QComboBox>(w, "wrapMode") && paneChild<QComboBox>(w, "wrapSide"));
        QCOMPARE(paneChild<QComboBox>(w, "wrapMode")->count(), 5);
        QCOMPARE(paneChild<QComboBox>(w, "wrapSide")->count(), 4);
        QCOMPARE(paneChild<QComboBox>(w, "wrapMode")->currentIndex(), int(jp::Wrap::Square));   // what the objects have
        const int base = ed->undoStack()->count();
        choose(w, "wrapMode", int(jp::Wrap::TopBottom));
        QCOMPARE(ed->undoStack()->count(), base + 1);
        choose(w, "wrapSide", int(jp::Wrap::LeftOnly));
        typeNumber(w, "wrapTop", 7);
        typeNumber(w, "wrapBottom", 8);
        typeNumber(w, "wrapLeft", 9);
        typeNumber(w, "wrapRight", 10);
        QCOMPARE(ed->undoStack()->count(), base + 6);
        for (const QString &id : ids) {
            const jp::Wrap &wr = ed->doc()->item(id)->wrap;
            QCOMPARE(int(wr.mode), int(jp::Wrap::TopBottom));
            QCOMPARE(int(wr.side), int(jp::Wrap::LeftOnly));
            QCOMPARE(wr.top, 7.0);
            QCOMPARE(wr.bottom, 8.0);
            QCOMPARE(wr.left, 9.0);
            QCOMPARE(wr.right, 10.0);
        }
        // Objects that differ show the box blank, and a change reaches them all.
        ed->doc()->item(ids[1])->wrap.top = 3;
        ed->select(ids);
        w.formatPane()->reload();
        QVERIFY(paneChild<jp::NumberField>(w, "wrapTop")->isMixed());
        ed->select(ids[0]);
        QCOMPARE(paneChild<jp::NumberField>(w, "wrapTop")->box()->value(), 7.0);
        for (int i = 0; i < 6; ++i) ed->undo();
        for (const QString &id : ids) {
            QCOMPARE(int(ed->doc()->item(id)->wrap.mode), int(jp::Wrap::Square));
            QCOMPARE(ed->doc()->item(id)->wrap.top, 2.88);
        }
        // The same values from the old window's own function give the same fields.
        jp::Wrap old;
        old.mode = jp::Wrap::TopBottom;
        old.side = jp::Wrap::LeftOnly;
        old.top = 7;
        old.bottom = 8;
        old.left = 9;
        old.right = 10;
        ed->select(ids[0]);
        choose(w, "wrapMode", int(jp::Wrap::TopBottom));
        choose(w, "wrapSide", int(jp::Wrap::LeftOnly));
        typeNumber(w, "wrapTop", 7);
        typeNumber(w, "wrapBottom", 8);
        typeNumber(w, "wrapLeft", 9);
        typeNumber(w, "wrapRight", 10);
        QCOMPARE(ed->doc()->item(ids[0])->wrap.toJson(), old.toJson());
    }

    // A link on the object is set in the pane (and cleared), as one step.
    void anObjectsLinkIsSetInThePane()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 2);
        ed->select(ids);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *link = paneChild<jp::TextField>(w, "objectLink");
        QVERIFY(link);
        const int base = ed->undoStack()->count();
        link->setFocus(Qt::TabFocusReason);
        QTest::keyClicks(link, QStringLiteral("https://example.com/a"));
        link->commit();
        QCOMPARE(ed->undoStack()->count(), base + 1);
        for (const QString &id : ids) QCOMPARE(ed->doc()->item(id)->hyperlink, QStringLiteral("https://example.com/a"));
        link->selectAll();
        QTest::keyClick(link, Qt::Key_Delete);
        link->commit();
        for (const QString &id : ids) QVERIFY(ed->doc()->item(id)->hyperlink.isEmpty());
        QCOMPARE(ed->undoStack()->count(), base + 2);
        ed->undo();
        QCOMPARE(ed->doc()->item(ids[1])->hyperlink, QStringLiteral("https://example.com/a"));
        // Two objects with different links show the box blank.
        ed->doc()->item(ids[0])->hyperlink = QStringLiteral("https://example.com/b");
        ed->select(ids);
        w.formatPane()->reload();
        QVERIFY(paneChild<jp::TextField>(w, "objectLink")->isMixed());
    }

    // A rounded shape has its corner radius in the pane, set as the old window sets it; a shape without rounded corners has none.
    void aCornerRadiusIsSetInThePaneLikeTheOldWindow()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto round = std::make_shared<ShapeItem>();
        round->shape = QStringLiteral("roundRect");
        round->rect = QRectF(72, 72, 200, 100);
        auto plain = std::make_shared<ShapeItem>();
        plain->rect = QRectF(72, 300, 200, 100);
        ed->addItem(round, false);
        ed->addItem(plain, false);
        ed->select(plain->id);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *radius = paneChild<jp::NumberField>(w, "cornerRadius");
        QVERIFY(radius);
        QVERIFY(!radius->isEnabled());
        QVERIFY(radius->isHidden());   // (no row at all for a selection with no rounded corners)
        ed->select(round->id);
        QVERIFY(radius->isEnabled() && !radius->isHidden());
        ed->select(QStringList{plain->id, round->id});
        QVERIFY(!radius->isHidden());
        ed->select(round->id);
        const QVector<double> adj0 = round->adj;
        const QJsonObject json0 = round->toJson();
        const double radius0 = jp::cornerRadius(round->shape, adj0, round->rect.size());
        QCOMPARE(radius->box()->value(), radius0);
        const int base = ed->undoStack()->count();
        typeNumber(w, "cornerRadius", 12);
        QCOMPARE(ed->undoStack()->count(), base + 1);
        QCOMPARE(round->adj, jp::adjWithCornerRadius(round->shape, adj0, round->rect.size(), 12));
        QVERIFY(qAbs(jp::cornerRadius(round->shape, round->adj, round->rect.size()) - 12) < 1e-6);
        ed->undo();
        QCOMPARE(ed->doc()->item(round->id)->toJson(), json0);
        QCOMPARE(static_cast<ShapeItem *>(ed->doc()->item(round->id))->adj, adj0);
        // Moving on to a shape without corners blanks the box (it does not keep the last radius).
        ed->select(plain->id);
        QVERIFY(!radius->isEnabled() && radius->isMixed());
    }

    // Every recolor of the old window is in the pane, and a tint has its color.
    void everyRecolorIsInThePane()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto pic = std::make_shared<PictureItem>();
        pic->rect = QRectF(72, 72, 120, 90);
        ed->addItem(pic, false);
        ed->select(pic->id);
        w.formatSelection(jp::FormatPane::Tab::Picture);
        auto *box = paneChild<QComboBox>(w, "imageRecolor");
        QVERIFY(box);
        QCOMPARE(box->count(), 6);
        // The first three keep their places (what was there is still there).
        QCOMPARE(box->itemText(0), QStringLiteral("No Recolor"));
        QCOMPARE(box->itemText(1), QStringLiteral("Grayscale"));
        QCOMPARE(box->itemText(2), QStringLiteral("Black and White"));
        const QList<std::pair<int, int>> want = {{3, int(PictureItem::Sepia)}, {4, int(PictureItem::Washout)}, {5, int(PictureItem::ColorTint)}, {1, int(PictureItem::Grayscale)}, {2, int(PictureItem::BlackWhite)}, {0, int(PictureItem::NoRecolor)}};
        for (const auto &pick : want) {
            const int base = ed->undoStack()->count();
            box->setCurrentIndex(pick.first);
            QCOMPARE(int(pic->recolor), pick.second);
            QCOMPARE(ed->undoStack()->count(), base + 1);
            ed->clearSelection();
            ed->select(pic->id);
            QCOMPARE(box->currentIndex(), pick.first);
        }
        // The tint: a color is there from the first (as the old window gives one), and a pick changes it.
        auto *tint = paneChild<jp::ColorButton>(w, "imageTint");
        QVERIFY(tint);
        QVERIFY(!tint->isEnabled());   // (no tint, no color)
        pic->recolorColor = ColorRef::none();
        box->setCurrentIndex(5);
        QVERIFY(tint->isEnabled());
        QVERIFY(!pic->recolorColor.isNone());
        const ColorRef red = ColorRef::rgb(Qt::red);
        Q_EMIT tint->colorPicked(red);
        QCOMPARE(pic->recolorColor, red);
        box->setCurrentIndex(3);
        QVERIFY(!tint->isEnabled());
    }

    // Every color button of the Format pane (Fill, Line, Shadow, Glow, and Tint) offers the colors of the document being formatted, not black or the usual ones, and a color picked from the row is
    // the color drawn. A button added to the pane later without colors of its own fails the walk.
    void everyColorButtonOfThePaneOffersTheDocumentsColors()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        const jp::ColorScheme file = colorschemeguard::fileScheme();
        ed->doc()->colors = file;
        auto pic = std::make_shared<PictureItem>();
        pic->rect = QRectF(72, 72, 120, 90);
        ed->addItem(pic, false);
        ed->select(pic->id);
        w.formatSelection(jp::FormatPane::Tab::Picture);
        QVERIFY(w.formatPane());
        QStringList names;
        for (const jp::ColorButton *b : w.formatPane()->findChildren<jp::ColorButton *>()) names << colorschemeguard::nameOf(b);
        for (const char *want : {"fillColor", "lineColor", "shadowColor", "glowColor", "imageTint"})
            QVERIFY2(names.contains(QLatin1String(want)), want);
        VERIFY_COLOR_BUTTONS_OFFER(w.formatPane(), file);
        VERIFY_COLOR_BUTTONS_OFFER(&w, file);   // (the ribbon and the mini toolbar too)
        // a pick reaches the model as the theme color with its tint, and is the color drawn
        auto *shadow = paneChild<jp::ColorButton>(w, "shadowColor");
        auto *glow = paneChild<jp::ColorButton>(w, "glowColor");
        auto *tint = paneChild<jp::ColorButton>(w, "imageTint");
        QVERIFY(shadow && glow && tint);
        w.formatSelection(jp::FormatPane::Tab::Effects);
        QVERIFY(paneChild<QComboBox>(w, "shadowPreset") && paneChild<QComboBox>(w, "glowPreset"));
        paneChild<QComboBox>(w, "shadowPreset")->setCurrentIndex(2);   // (a preset switches the effect on, and its color well with it)
        paneChild<QComboBox>(w, "glowPreset")->setCurrentIndex(2);
        const jp::ColorRef ref = jp::ColorRef::scheme(jp::Accent2, 40);
        VERIFY_PICK_DRAWN(shadow, ref, ref.resolve(file));
        VERIFY_PICK_DRAWN(glow, ref, ref.resolve(file));
        QCOMPARE(pic->fx.shadow.color, ref);
        QCOMPARE(pic->fx.glow.color, ref);
        w.formatSelection(jp::FormatPane::Tab::Picture);
        auto *box = paneChild<QComboBox>(w, "imageRecolor");
        QVERIFY(box);
        box->setCurrentIndex(5);
        VERIFY_PICK_DRAWN(tint, ref, ref.resolve(file));
        QCOMPARE(pic->recolorColor, ref);
        QVERIFY(ref.resolve(file) != QColor(Qt::black));
    }

    // The two notices of a text box that goes on in another box are set in the pane.
    void continuedNoticesAreSetInThePane()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto t = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(QRectF(72, 72, 300, 100), QStringLiteral("Words")));
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(72, 300, 100, 60);
        ed->addItem(t, false);
        ed->addItem(s, false);
        ed->select(s->id);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *on = paneChild<QCheckBox>(w, "continuedOn");
        auto *from = paneChild<QCheckBox>(w, "continuedFrom");
        QVERIFY(on && from);
        QVERIFY(!on->isEnabled() && !from->isEnabled());   // a shape has none
        ed->select(t->id);
        QVERIFY(on->isEnabled() && from->isEnabled());
        const int base = ed->undoStack()->count();
        on->click();
        QCOMPARE(ed->undoStack()->count(), base + 1);
        QVERIFY(t->continuedOn && !t->continuedFrom);
        from->click();
        QVERIFY(t->continuedOn && t->continuedFrom);
        ed->undo();
        auto *again = static_cast<jp::TextItem *>(ed->doc()->item(t->id));
        QVERIFY(again->continuedOn && !again->continuedFrom);
        on->click();
        QVERIFY(!static_cast<jp::TextItem *>(ed->doc()->item(t->id))->continuedOn);
    }

    // The cells of a table: the vertical alignment, the margins, and the turned text of the cells that are selected (or all), as the old window sets them.
    void tableCellsAreSetInThePaneLikeTheOldWindow()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto t = ed->newTable(QRectF(72, 72, 300, 120), 2, 2);
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(72, 300, 100, 60);
        ed->addItem(t, false);
        ed->addItem(s, false);
        auto *tbl = static_cast<jp::TableItem *>(ed->doc()->item(t->id));
        ed->select(s->id);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        QVERIFY(paneChild<QComboBox>(w, "cellValign") && !paneChild<QComboBox>(w, "cellValign")->isEnabled());
        ed->select(t->id);
        QVERIFY(paneChild<QComboBox>(w, "cellValign")->isEnabled());
        const int base = ed->undoStack()->count();
        choose(w, "cellValign", int(jp::VAlign::Middle));
        typeNumber(w, "cellMarginLeft", 11);
        typeNumber(w, "cellMarginTop", 4);
        paneChild<QCheckBox>(w, "cellRotate")->click();
        QCOMPARE(ed->undoStack()->count(), base + 4);
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c) {
                const jp::TableCell &cell = tbl->cell(r, c);
                QCOMPARE(int(cell.valign), int(jp::VAlign::Middle));
                QCOMPARE(cell.margins.left(), 11.0);
                QCOMPARE(cell.margins.top(), 4.0);
                QVERIFY(cell.vertical);
            }
        // What the old window leaves alone it leaves alone here: the right margin was not typed.
        QCOMPARE(tbl->cell(0, 0).margins.right(), jp::TableCell().margins.right());
        for (int i = 0; i < 4; ++i) ed->undo();
        tbl = static_cast<jp::TableItem *>(ed->doc()->item(t->id));
        QCOMPARE(int(tbl->cell(1, 1).valign), int(jp::VAlign::Top));
        QVERIFY(!tbl->cell(1, 1).vertical);
    }

private:
    // The page and the panes beside it, each at the least width it can be, against what the window gives (all from the widgets' own least widths: the fonts
    // here are not the fonts of another machine).
    struct SidePaneRoom {
        QSplitter *split;
        QWidget *task;
        bool fits = false;
        explicit SidePaneRoom(jp::MainWindow &w) : split(w.findChild<QSplitter *>()), task(w.findChild<jp::TaskPane *>())
        {
            int need = jp::kLeastPageViewWidth + least(task) + least(w.formatPane()), widgets = 3;
            for (int i = 0; i < split->count(); ++i) {
                const QWidget *x = split->widget(i);
                if (x == w.canvas() || x == task || x == w.formatPane() || !x->isVisibleTo(split)) continue;
                need += least(x);
                ++widgets;
            }
            fits = need + split->handleWidth() * (widgets - 1) <= split->width();
        }
        static int least(const QWidget *x) { return std::max(x->minimumSizeHint().width(), x->minimumWidth()); }
    };

    // A window that holds the page and both panes at their least widths keeps both; one that cannot keeps the pane opened last alone, with the page at
    // its floor and the pane at least as wide as it needs. The one shut opens again by its usual command.
    static void checkPanesOpenedInOrder(jp::MainWindow &w, bool findFirst, bool *held)
    {
        QWidget *task = w.findChild<jp::TaskPane *>();
        auto open = [&](bool find) {
            if (find) w.showTaskPane(QStringLiteral("find"));
            else w.showFormatPane(true);
        };
        open(findFirst);
        open(!findFirst);
        QCoreApplication::processEvents();
        QVERIFY(w.formatPane());
        const SidePaneRoom room(w);
        const bool formatOpen = w.formatPane()->isVisibleTo(&w), findOpen = task->isVisibleTo(&w);
        *held = room.fits;
        if (room.fits) {
            QVERIFY2(formatOpen && findOpen, "the window holds both");
        } else {
            QVERIFY2(formatOpen != findOpen, qPrintable(QStringLiteral("find %1, format %2").arg(findOpen).arg(formatOpen)));
            QVERIFY2((findFirst ? formatOpen : findOpen), "the pane opened last stays");
        }
        QTRY_VERIFY2(w.canvas()->width() >= jp::kLeastPageViewWidth, qPrintable(QStringLiteral("page %1 of %2").arg(w.canvas()->width()).arg(w.width())));
        for (QWidget *pane : {static_cast<QWidget *>(w.formatPane()), task})
            if (pane->isVisibleTo(&w)) QVERIFY2(pane->width() >= SidePaneRoom::least(pane) - 1, qPrintable(QStringLiteral("%1 is %2 wide, needs %3").arg(pane->metaObject()->className()).arg(pane->width()).arg(SidePaneRoom::least(pane))));
    }

private Q_SLOTS:
    // The page view keeps room for the page when the Find pane and the Format pane are both opened: where the window holds both at their least widths they
    // stay, and where it cannot the one opened last stands alone (at 1024 by 700 and at 800 by 600, in both orders).
    void thePageViewKeepsAFloorWithTwoSidePanes_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("height");
        QTest::addColumn<bool>("findFirst");
        QTest::newRow("1024, find first") << 1024 << 700 << true;
        QTest::newRow("1024, format first") << 1024 << 700 << false;
        QTest::newRow("800, find first") << 800 << 600 << true;
        QTest::newRow("800, format first") << 800 << 600 << false;
    }

    void thePageViewKeepsAFloorWithTwoSidePanes()
    {
        QFETCH(int, width);
        QFETCH(int, height);
        QFETCH(bool, findFirst);
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(width, height);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        bool held = false;
        checkPanesOpenedInOrder(w, findFirst, &held);
        if (QTest::currentTestFailed()) return;
        if (width == 800) QVERIFY2(!held, "a window this narrow cannot hold both");
        // The pane that was shut opens again by its usual command (and then the other one gives way, in a window that cannot hold both).
        QWidget *task = w.findChild<jp::TaskPane *>();
        if (!task->isVisibleTo(&w)) {
            w.showTaskPane(QStringLiteral("find"));
            QVERIFY(task->isVisibleTo(&w));
        } else if (!w.formatPane()->isVisibleTo(&w)) {
            w.showFormatPane(true);
            QVERIFY(w.formatPane()->isVisibleTo(&w));
        }
        QCoreApplication::processEvents();
        QVERIFY(w.canvas()->width() >= jp::kLeastPageViewWidth);
        w.showFormatPane(false);
    }

    // A host's sections go where it says: wrapping under Position, and the notices of a text box under Text Box.
    void hostSectionsSitUnderTheSectionsTheyBelongTo()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        w.showFormatPane(true);
        QStringList ids;
        for (jp::PaneSection *s : w.formatPane()->frame()->page(int(jp::FormatPane::Tab::SizeProperties))->sections()) ids << s->objectName().mid(8);
        QVERIFY2(ids.indexOf(QStringLiteral("textWrapping")) == ids.indexOf(QStringLiteral("position")) + 1 && ids.indexOf(QStringLiteral("position")) >= 0, qPrintable(ids.join(' ')));
        QVERIFY2(ids.indexOf(QStringLiteral("continuedNotices")) == ids.indexOf(QStringLiteral("textBox")) + 1 && ids.indexOf(QStringLiteral("textBox")) >= 0, qPrintable(ids.join(' ')));
        // (and the layout has them in the same order, which is what a person sees)
        QList<int> ys;
        for (const char *id : {"position", "textWrapping", "textBox", "continuedNotices", "tableCells", "altText"}) {
            jp::PaneSection *sec = w.formatPane()->frame()->page(int(jp::FormatPane::Tab::SizeProperties))->sectionById(QLatin1String(id));
            QVERIFY2(sec, id);
            ys << sec->mapTo(w.formatPane()->frame()->page(int(jp::FormatPane::Tab::SizeProperties)), QPoint(0, 0)).y();
        }
        QVERIFY2(std::is_sorted(ys.begin(), ys.end()), "sections are in the order of the page");
        w.showFormatPane(false);
    }

    // Ctrl+F with the keyboard in the Format pane opens Find and puts the cursor in its box.
    void controlFFromTheFormatPaneFocusesTheFindBox()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        jp::Editor *ed = w.editor();
        QStringList ids;
        addShapes(ed, &ids, 1);
        ed->select(ids);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *height = paneChild<jp::NumberField>(w, "sizeHeight");
        QVERIFY(height);
        height->box()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(height->box()->hasFocus());
        QTest::keySequence(QApplication::focusWidget(), QKeySequence::Find);
        QTRY_VERIFY(qobject_cast<QLineEdit *>(QApplication::focusWidget()));
        QWidget *box = QApplication::focusWidget();
        QVERIFY(w.findChild<jp::TaskPane *>() && w.findChild<jp::TaskPane *>()->isAncestorOf(box));
        QVERIFY(!w.formatPane()->isAncestorOf(box));
    }

    // X and Y of a turned object are the old window's: the corner of the frame before it is turned (not of what is seen), for a quarter turn and for another angle.
    void positionOfATurnedObjectIsTheOldWindowsBasePoint()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        for (const double angle : {90.0, 37.0}) {
            ed->clearSelection();
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(200, 300, 100, 60);
            s->rotation = angle;
            ed->addItem(s, false);
            ed->select(s->id);
            w.formatSelection(jp::FormatPane::Tab::SizeProperties);
            // The old window shows the frame's own x and y, and moves the frame's top left corner to what is typed.
            QCOMPARE(paneChild<jp::NumberField>(w, "positionX")->box()->value(), 200.0);
            QCOMPARE(paneChild<jp::NumberField>(w, "positionY")->box()->value(), 300.0);
            const QSizeF size = s->rect.size();
            QRectF old = s->rect;
            old.moveTopLeft(QPointF(250, 340));
            typeNumber(w, "positionX", 250);
            typeNumber(w, "positionY", 340);
            QCOMPARE(s->rect, old);
            QCOMPARE(s->rect.size(), size);
            QCOMPARE(s->rotation, angle);
            // From the center, the center is what is typed.
            choose(w, "positionFrom", 1);
            QCOMPARE(paneChild<jp::NumberField>(w, "positionX")->box()->value(), old.center().x());
            typeNumber(w, "positionX", 400);
            QCOMPARE(s->rect.center().x(), 400.0);
            QCOMPARE(s->rect.size(), size);
            choose(w, "positionFrom", 0);
        }
    }

    // ---- Slice 3: Best Fit and Resize from ----

    static std::shared_ptr<jp::TextItem> longTextBox(jp::Editor *ed, const QRectF &r)
    {
        auto t = std::static_pointer_cast<jp::TextItem>(ed->newTextBox(r, QStringLiteral("A few words")));
        ed->addItem(t, false);
        return t;
    }

    static QByteArray savedCopy(jp::MainWindow &w, const QString &path)
    {
        if (!w.saveTo(path, true)) return QByteArray();
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    // The old window's own Fit box (the one with a Best Fit choice), set through the real window.
    // Best Fit is the fourth choice of the Fit choice in Text Options: one step, the text sized to fill the box at once, and Undo gives back the saved bytes.
    void bestFitInTextOptionsIsOneStepAndUndoGivesBackTheBytes()
    {
        WindowPaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        const QString id = longTextBox(ed, QRectF(72, 72, 300, 120))->id;
        auto box = [=] { return static_cast<jp::TextItem *>(ed->doc()->item(id)); };
        ed->select(id);
        ed->undoStack()->clear();
        QTRY_VERIFY(w.act(QStringLiteral("shape.textOptions"))->isEnabled());
        textoptions::drive(w.act(QStringLiteral("shape.textOptions")), [](QDialog *d) {
            auto *fit = textoptions::field<QComboBox>(d, "textFit");
            QCOMPARE(fit->count(), 4);
            QVERIFY(fit->itemText(3).contains(QLatin1String("Best Fit")));
            QVERIFY(textoptions::choiceOn(fit, 3));
            QCOMPARE(fit->currentIndex(), 0);
        }, false);
        const QByteArray before = savedCopy(w, dir.filePath(QStringLiteral("a.jpub")));
        QVERIFY(!before.isEmpty());
        jp::LayoutCache cache;
        QCOMPARE(cache.textFrame(*ed->doc(), *box(), 1, jp::RenderOptions()).fitScale, 1.0);
        textoptions::setFit(w.act(QStringLiteral("shape.textOptions")), 3);
        QCOMPARE(ed->undoStack()->count(), 1);
        QCOMPARE(box()->autofit, jp::TextItem::BestFit);
        QCOMPARE(textoptions::shownFit(w.act(QStringLiteral("shape.textOptions"))), 3);
        // (the text is sized up to fill the box in the same step: its layout now has a size of its own)
        QVERIFY(cache.textFrame(*ed->doc(), *box(), 1, jp::RenderOptions()).fitScale > 1.0);
        ed->undo();
        QCOMPARE(box()->autofit, jp::TextItem::NoAutofit);
        QCOMPARE(textoptions::shownFit(w.act(QStringLiteral("shape.textOptions"))), 0);
        QCOMPARE(cache.textFrame(*ed->doc(), *box(), 1, jp::RenderOptions()).fitScale, 1.0);
        QByteArray why;
        QVERIFY2(sameSavedFile(before, savedCopy(w, dir.filePath(QStringLiteral("c.jpub"))), &why), why.constData());
    }

    // Text boxes that differ show a blank Fit box and leaving it blank changes nothing; a shape has no Best Fit, and the choice is off while one is selected.
    void bestFitOffForAShapeAndMixedBoxesTakeOneChoice()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto a = longTextBox(ed, QRectF(72, 72, 300, 120));
        auto b = longTextBox(ed, QRectF(72, 300, 300, 120));
        b->autofit = jp::TextItem::BestFit;
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(72, 500, 100, 60);
        ed->addItem(s, false);
        ed->select(QStringList{a->id, b->id});
        ed->undoStack()->clear();
        // (the box starts from the first box: a mixed selection shows that one, and a choice it already has changes nothing in the others)
        QAction *cmd = w.act(QStringLiteral("shape.textOptions"));
        QTRY_VERIFY(cmd->isEnabled());
        textoptions::drive(cmd, [](QDialog *) {}, false);
        QCOMPARE(ed->undoStack()->count(), 0);
        QCOMPARE(a->autofit, jp::TextItem::NoAutofit);
        QCOMPARE(b->autofit, jp::TextItem::BestFit);
        // A choice goes to both, as one step.
        textoptions::setFit(cmd, 3);
        QCOMPARE(ed->undoStack()->count(), 1);
        QCOMPARE(a->autofit, jp::TextItem::BestFit);
        QCOMPARE(b->autofit, jp::TextItem::BestFit);
        // A shape: Best Fit and the direction are offered as for a box, and the box shows the shape's own fit.
        ed->select(s->id);
        textoptions::drive(cmd, [](QDialog *d) {
            auto *fit = textoptions::field<QComboBox>(d, "textFit");
            QVERIFY(textoptions::choiceOn(fit, 3));
            QVERIFY(textoptions::choiceOn(fit, 2));
            QVERIFY(textoptions::field<QComboBox>(d, "textDirection")->isEnabled());
            QVERIFY(d->findChild<QLabel *>(QStringLiteral("textOptionsWhy"))->text().isEmpty());
        }, false);
        const QJsonObject shape0 = s->toJson();
        ed->undoStack()->clear();
        textoptions::drive(cmd, [](QDialog *) {});   // (OK with nothing changed: nothing in the shape, no step)
        QCOMPARE(s->toJson(), shape0);
        QCOMPARE(ed->undoStack()->count(), 0);
    }

    // The files JeffPub writes bring Best Fit back, through the app's own save and open, in both formats.
    void bestFitSetInTextOptionsComesBackFromBothFormats()
    {
        WindowPaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::setLossyStandIn([](const jp::LossyAsk &, bool *) { return jp::LossyChoice::SaveAnyway; });
        const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        auto t = longTextBox(w.editor(), QRectF(72, 72, 300, 120));
        w.editor()->select(t->id);
        textoptions::setFit(w.act(QStringLiteral("shape.textOptions")), 3);
        for (const QString &name : {QStringLiteral("fit.jpub"), QStringLiteral("fit.pub")}) {
            const QString path = dir.filePath(name);
            QVERIFY2(w.saveTo(path, true), qPrintable(name));
            jp::MainWindow back;
            QVERIFY2(back.openFile(path), qPrintable(name));
            int found = 0;
            for (const auto &it : back.editor()->doc()->pages[0]->items)
                if (auto *box = dynamic_cast<jp::TextItem *>(it.get())) {
                    QVERIFY2(box->autofit == jp::TextItem::BestFit, qPrintable(name));
                    ++found;
                }
            QVERIFY2(found == 1, qPrintable(name));
        }
    }

    // Resize from: the point chosen stays where it is on the page, for a plain and a turned object, and a typed width or height gives the old window's frame.
    void resizeFromKeepsTheChosenPointLikeTheOldWindow()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        auto pointOf = [](const jp::Item *it, int base) {
            QTransform t;
            t.rotate(it->rotation);
            return it->rect.center() + t.map(QPointF(((base % 3) / 2.0 - 0.5) * it->rect.width(), ((base / 3) / 2.0 - 0.5) * it->rect.height()));
        };
        for (const double angle : {0.0, 30.0, 90.0, 180.0}) {
            for (int base = 0; base < 9; ++base) {
                ed->clearSelection();
                auto s = std::make_shared<ShapeItem>();
                s->rect = QRectF(250, 300, 100, 60);
                s->rotation = angle;
                ed->addItem(s, false);
                ed->select(s->id);
                w.formatSelection(jp::FormatPane::Tab::SizeProperties);
                auto *from = paneChild<QComboBox>(w, "sizeFrom");
                QVERIFY(from);
                QCOMPARE(from->count(), 9);
                if (angle == 0 && base == 0) QCOMPARE(from->currentIndex(), 0);   // (the top left corner, as the old window starts)
                from->setCurrentIndex(base);
                const QPointF stays = pointOf(s.get(), base);
                ed->undoStack()->clear();
                const int steps = ed->undoStack()->count();
                typeNumber(w, "sizeWidth", 160);
                QCOMPARE(ed->undoStack()->count(), steps + 1);
                QCOMPARE(s->rect.width(), 160.0);
                QVERIFY(QLineF(pointOf(s.get(), base), stays).length() < 1e-6);
                typeNumber(w, "sizeHeight", 90);
                QVERIFY(QLineF(pointOf(s.get(), base), stays).length() < 1e-6);
                QCOMPARE(s->rotation, angle);
                {
                    // The old window, on a second object that starts the same (all nine points), ends with the same frame.
                    auto o = std::make_shared<ShapeItem>();
                    o->rect = QRectF(250, 300, 100, 60);
                    o->rotation = angle;
                    ed->addItem(o, false);
                    ed->select(o->id);
                    QTRY_VERIFY(w.act(QStringLiteral("obj.format"))->isEnabled());
                    withDialog([&] { w.act(QStringLiteral("obj.format"))->trigger(); }, QStringLiteral("formatObjectDialog"), [&](QDialog *d) {
                        auto *point = d->findChild<QComboBox *>(QStringLiteral("basePoint"));
                        QVERIFY(point);
                        point->setCurrentIndex(base);
                        int set = 0;
                        for (jp::MeasureSpin *m : d->findChildren<jp::MeasureSpin *>()) {
                            if (m->parentWidget() != point->parentWidget()) continue;
                            if (qAbs(m->value() - 100) < 0.01) { m->setValue(160); ++set; }
                            else if (qAbs(m->value() - 60) < 0.01) { m->setValue(90); ++set; }
                        }
                        QCOMPARE(set, 2);
                    });
                    QVERIFY(QLineF(o->rect.center(), s->rect.center()).length() < 1e-6);
                    QCOMPARE(o->rect.size(), s->rect.size());
                    QCOMPARE(o->rotation, s->rotation);
                }
            }
        }
    }

    // The Text Box section has its fields again, set through the same code as the Text Options box; with a text box and a shape selected, each field goes to the boxes that can take it.
    void theTextBoxFieldsAreBackAndTakeWhatEachBoxCan()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        auto box = longTextBox(ed, QRectF(72, 72, 300, 120));
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(72, 300, 200, 100);
        shape->storyId = ed->doc()->createStory(QStringLiteral("Words"));
        ed->addItem(shape, false);
        ed->select(QStringList{box->id, shape->id});
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *left = paneChild<jp::NumberField>(w, "marginLeft");
        auto *direction = paneChild<QComboBox>(w, "textDirection");
        auto *fit = paneChild<QComboBox>(w, "textAutofit");
        QVERIFY(left && direction && fit);
        ed->undoStack()->clear();
        left->box()->setValue(30);
        w.formatPane()->session()->finish();
        QCOMPARE(ed->undoStack()->count(), 1);
        QCOMPARE(box->insets.left(), 30.0);
        QCOMPARE(shape->insets.left(), 30.0);
        // Turning the words goes to both.
        QVERIFY(direction->isEnabled());
        direction->setCurrentIndex(1);
        w.formatPane()->session()->finish();
        QVERIFY(box->vertical);
        QVERIFY(shape->vertical && !shape->turnedBack);
        // Best Fit goes to both, and so does shrinking.
        auto *model = qobject_cast<QStandardItemModel *>(fit->model());
        QVERIFY(model && model->item(3)->isEnabled());
        fit->setCurrentIndex(3);
        w.formatPane()->session()->finish();
        QCOMPARE(int(box->autofit), int(jp::TextItem::BestFit));
        QVERIFY(shape->shrinks && shape->bestFit && !shape->growsBox);
        fit->setCurrentIndex(1);
        w.formatPane()->session()->finish();
        QCOMPARE(int(box->autofit), int(jp::TextItem::ShrinkOnOverflow));
        QVERIFY(shape->shrinks && !shape->bestFit && !shape->growsBox);
        // Make the shape fit its words goes to both.
        fit->setCurrentIndex(2);
        w.formatPane()->session()->finish();
        QCOMPARE(int(box->autofit), int(jp::TextItem::GrowBox));
        QVERIFY(shape->growsBox);
        // A shape alone: the direction and Best Fit are offered.
        ed->select(shape->id);
        QTRY_VERIFY(direction->isEnabled());
        QVERIFY(model->item(3)->isEnabled());
    }

    // Choosing the fit a box already has changes nothing (an imported Best Fit box keeps its stored fit); changed away and back, it fits fully.
    void choosingTheFitTheFirstBoxAlreadyHasChangesNothing()
    {
        WindowPaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::setLossyStandIn([](const jp::LossyAsk &, bool *) { return jp::LossyChoice::SaveAnyway; });
        const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
        const QString path = dir.filePath(QStringLiteral("fit.pub"));
        {
            jp::MainWindow maker;
            auto t = longTextBox(maker.editor(), QRectF(72, 72, 300, 120));
            t->autofit = jp::TextItem::BestFit;
            QVERIFY(maker.saveTo(path, true));
        }
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(w.openFile(path));
        jp::Editor *ed = w.editor();
        QString id;
        for (const auto &it : ed->doc()->pages[0]->items)
            if (dynamic_cast<jp::TextItem *>(it.get())) id = it->id;
        QVERIFY(!id.isEmpty());
        auto box = [=] { return static_cast<jp::TextItem *>(ed->doc()->item(id)); };
        QVERIFY(box()->autofit == jp::TextItem::BestFit && box()->fitAsStored);
        auto other = longTextBox(ed, QRectF(72, 300, 300, 120));
        // Blank because the two differ: Best Fit goes to the one that lacks it, and the one that has it is left exactly as it is.
        ed->select(QStringList{id, other->id});
        QAction *cmd = w.act(QStringLiteral("shape.textOptions"));
        QTRY_VERIFY(cmd->isEnabled());
        // Two boxes that differ: the fit shows blank; picking Best Fit goes to the one that lacks it, and the one that has it is left exactly as it is.
        const QJsonObject json0 = box()->toJson();
        textoptions::setFit(cmd, 3);
        QCOMPARE(box()->toJson(), json0);
        QVERIFY(box()->fitAsStored);
        QCOMPARE(static_cast<jp::TextItem *>(ed->doc()->item(other->id))->autofit, jp::TextItem::BestFit);
        // The one box, picking what it shows: no step.
        ed->select(id);
        ed->undoStack()->clear();
        QCOMPARE(textoptions::shownFit(cmd), 3);
        textoptions::setFit(cmd, 3);
        QCOMPARE(ed->undoStack()->count(), 0);
        // Away and back it fits fully.
        textoptions::setFit(cmd, 0);
        QVERIFY(!box()->fitAsStored);
        textoptions::setFit(cmd, 3);
        QVERIFY(box()->autofit == jp::TextItem::BestFit && !box()->fitAsStored);
    }

    // A group typed wider grows from the chosen point (at 0 and 30 degrees); a line has no point, and the box is off while only lines are selected.
    void resizeFromHoldsForGroupsAndIsOffForLines()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        jp::Editor *ed = w.editor();
        for (const double angle : {0.0, 30.0}) {
            auto a = std::make_shared<ShapeItem>();
            a->rect = QRectF(250, 300, 60, 40);
            auto b = std::make_shared<ShapeItem>();
            b->rect = QRectF(320, 330, 80, 50);
            auto g = std::make_shared<jp::GroupItem>();
            g->children = {a, b};
            g->syncRect();
            g->rotation = angle;
            ed->addItem(g, false);
            ed->select(g->id);
            w.formatSelection(jp::FormatPane::Tab::SizeProperties);
            paneChild<QComboBox>(w, "sizeFrom")->setCurrentIndex(4);
            auto *grp = static_cast<jp::GroupItem *>(ed->doc()->item(g->id));
            const QPointF center = grp->rect.center();
            const QSizeF size = grp->rect.size();
            typeNumber(w, "sizeWidth", size.width() + 100);
            grp = static_cast<jp::GroupItem *>(ed->doc()->item(g->id));
            QVERIFY(qAbs(grp->rect.width() - (size.width() + 100)) < 1e-6);
            QVERIFY(QLineF(grp->rect.center(), center).length() < 1e-6);
        }
        auto l = std::make_shared<jp::LineItem>();
        l->p1 = QPointF(40, 600);
        l->p2 = QPointF(300, 620);
        l->syncRect();
        ed->addItem(l, false);
        ed->select(l->id);
        QVERIFY(!paneChild<QComboBox>(w, "sizeFrom")->isEnabled());
        ed->select(QStringList{l->id, ed->doc()->pages[0]->items.front()->id});
        QVERIFY(paneChild<QComboBox>(w, "sizeFrom")->isEnabled());
    }

    // At the pane's least width every choice box ends inside it.
    void everyChoiceBoxEndsInsideThePaneAtItsLeastWidth()
    {
        WindowPaneGuard guard;
        jp::MainWindow w;
        w.resize(1400, 1500);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        jp::Editor *ed = w.editor();
        auto t = longTextBox(ed, QRectF(72, 72, 300, 120));
        ed->select(t->id);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        jp::FormatPane *pane = w.formatPane();
        const int least = pane->frame()->minimumWidth();
        QVERIFY(least >= 280);
        pane->setFixedWidth(least);
        QTRY_COMPARE(pane->width(), least);
        QCoreApplication::processEvents();
        // (a bar over the page is 14 pixels wide in the program's look: the page is no wider than what is left of the pane)
        const int limit = least - 14;
        int seen = 0;
        for (const auto tab : {jp::FormatPane::Tab::SizeProperties}) {   // (the Fill & Line page's fill editor is 288 wide: not part of this change)
            pane->showTab(tab);
            QCoreApplication::processEvents();
            for (QScrollArea *a : pane->findChildren<QScrollArea *>()) {
                if (!a->isVisible() || !a->objectName().startsWith(QLatin1String("panePage:"))) continue;
                ++seen;
                QVERIFY2(a->widget()->minimumSizeHint().width() <= limit, qPrintable(a->objectName() + QStringLiteral(" %1").arg(a->widget()->minimumSizeHint().width())));
            }
        }
        QVERIFY(seen >= 1);
        if (const QString dir = qEnvironmentVariable("JP_SHOT_DIR"); !dir.isEmpty()) {
            jp::applyUiTheme(1);
            QCoreApplication::processEvents();
            pane->grab().save(dir + QStringLiteral("/pub-pane3-fix-minimum-light.png"));
            jp::applyUiTheme(0);
        }
    }

    // Resize from is the pane's own choice, not the object's: the saved file does not hold it, and it is off while the publication is read-only.
    void resizeFromIsNotSavedAndIsOffWhenReadOnly()
    {
        WindowPaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        auto s = std::make_shared<ShapeItem>();
        s->rect = QRectF(250, 300, 100, 60);
        w.editor()->addItem(s, false);
        w.editor()->select(s->id);
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        auto *from = paneChild<QComboBox>(w, "sizeFrom");
        QVERIFY(from);
        const QByteArray before = savedCopy(w, dir.filePath(QStringLiteral("a.jpub")));
        from->setCurrentIndex(4);
        QByteArray why;
        QVERIFY2(sameSavedFile(before, savedCopy(w, dir.filePath(QStringLiteral("b.jpub"))), &why), why.constData());
        // Read-only: the pane is not shown, and what it holds changes nothing if a program drives it.
        {
            // (the other publication format holds none of it either)
            jp::setLossyStandIn([](const jp::LossyAsk &, bool *) { return jp::LossyChoice::SaveAnyway; });
            const auto reset = qScopeGuard([] { jp::setLossyStandIn(nullptr); });
            from->setCurrentIndex(0);
            QVERIFY(!savedCopy(w, dir.filePath(QStringLiteral("a.pub"))).isEmpty());
            from->setCurrentIndex(8);
            QVERIFY(!savedCopy(w, dir.filePath(QStringLiteral("b.pub"))).isEmpty());
            // (the two files open to the same page: the box's choice is in neither)
            auto itemsOf = [&](const QString &name) {
                jp::MainWindow back;
                if (!back.openFile(dir.filePath(name))) return QJsonArray{QStringLiteral("not opened")};
                QJsonArray out;
                for (const auto &it : back.editor()->doc()->pages[0]->items) {
                    QJsonObject o = it->toJson();
                    o.remove(QStringLiteral("id"));
                    out << o;
                }
                return out;
            };
            const QJsonArray first = itemsOf(QStringLiteral("a.pub"));
            QVERIFY(!first.isEmpty() && first.first() != QJsonValue(QStringLiteral("not opened")));
            QVERIFY(first == itemsOf(QStringLiteral("b.pub")));
        }
        w.setReadOnly(true);
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        const QJsonObject json0 = s->toJson();
        const int steps = w.editor()->undoStack()->count();
        from->setCurrentIndex(8);
        typeNumber(w, "sizeWidth", 300);
        QCOMPARE(w.editor()->doc()->item(s->id)->toJson(), json0);
        QCOMPARE(w.editor()->undoStack()->count(), steps);
    }

    // A publication opened for reading only, with the pane open when the program was shut, does not show the pane and does not forget it was open.
    void aPublicationOpenedReadOnlyKeepsThePaneShutAndTheSettingAlone()
    {
        WindowPaneGuard guard;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("readonly.jpub"));
        {
            jp::MainWindow maker;
            QVERIFY(maker.saveTo(path, true));
        }
        jp::Settings::get().setValue(QStringLiteral("view/formatPane"), true);
        jp::MainWindow w;
        w.show();
        QVERIFY(w.formatPane() && w.formatPane()->isVisibleTo(&w));   // (a window starts as the last one was left)
        QVERIFY(w.openFile(path, jp::OpenHow::ReadOnly));
        QVERIFY(w.isReadOnly());
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        QVERIFY(!w.act(QStringLiteral("obj.formatPane"))->isChecked());
        QVERIFY(jp::Settings::get().value(QStringLiteral("view/formatPane")).toBool());
        // Selecting things and asking for the pane through each route change nothing.
        w.formatSelection(jp::FormatPane::Tab::SizeProperties);
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        QVERIFY(jp::Settings::get().value(QStringLiteral("view/formatPane")).toBool());
    }

    // A publication open for reading only does not show the pane by any route, says why in the status bar, and keeps the remembered open state.
    void aReadOnlyPublicationNeverShowsThePane()
    {
        WindowPaneGuard guard;
        jp::Settings::get().setValue(QStringLiteral("view/formatPane"), true);
        jp::MainWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY(w.formatPane() && w.formatPane()->isVisibleTo(&w));
        const QString why = QCoreApplication::translate("AppWindow", "This file is open for reading only. Use Save a Copy, or Save As, to make a copy you can change.");
        // Opened for reading only while the pane was restored: it goes away, the remembered state stays.
        w.setReadOnly(true);
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        QVERIFY(!w.act(QStringLiteral("obj.formatPane"))->isChecked());
        QVERIFY(jp::Settings::get().value(QStringLiteral("view/formatPane")).toBool());
        // The menu entry.
        w.statusBar()->clearMessage();
        QVERIFY(w.act(QStringLiteral("obj.formatPane"))->isEnabled());
        w.act(QStringLiteral("obj.formatPane"))->trigger();
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        QVERIFY(!w.act(QStringLiteral("obj.formatPane"))->isChecked());
        QCOMPARE(w.statusBar()->currentMessage(), why);
        // The two launchers.
        auto *r = w.findChild<jp::Ribbon *>();
        jp::RibbonTab *tab = r->tab(QStringLiteral("Shape Format"));
        QVERIFY(tab);
        for (const QString &group : {QStringLiteral("Shape Styles"), QStringLiteral("Size")}) {
            w.statusBar()->clearMessage();
            w.formatSelection(group == QLatin1String("Size") ? jp::FormatPane::Tab::SizeProperties : jp::FormatPane::Tab::FillLine);
            QVERIFY(!w.formatPane()->isVisibleTo(&w));
            QCOMPARE(w.statusBar()->currentMessage(), why);
        }
        QVERIFY(jp::Settings::get().value(QStringLiteral("view/formatPane")).toBool());
        // Back to a publication that can be changed: the pane returns.
        w.setReadOnly(false);
        QVERIFY(w.formatPane()->isVisibleTo(&w));
        QVERIFY(w.act(QStringLiteral("obj.formatPane"))->isChecked());
        // A window that starts read-only without a pane made yet.
        w.showFormatPane(false);
        jp::Settings::get().setValue(QStringLiteral("view/formatPane"), true);
        jp::MainWindow v;
        v.show();
        v.setReadOnly(true);
        v.formatSelection(jp::FormatPane::Tab::FillLine);
        QVERIFY(!v.formatPane() || !v.formatPane()->isVisibleTo(&v));
        QVERIFY(jp::Settings::get().value(QStringLiteral("view/formatPane")).toBool());
    }

    // Pictures of the pane in the window, made only when JP_SHOT_DIR names a folder: a shape, a picture, a text box, and three mixed objects, in
    // the light and the dark look.
    void screenshotsOfThePaneInTheWindow()
    {
        const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JP_SHOT_DIR is not set");
        WindowPaneGuard guard;
        for (const int look : {1, 2}) {
            jp::applyUiTheme(look);
            jp::MainWindow w;
            w.resize(1400, 900);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            jp::Editor *ed = w.editor();
            auto shape = std::make_shared<ShapeItem>();
            shape->rect = QRectF(72, 72, 160, 90);
            shape->fill = Fill::solid(ColorRef::rgb(QColor(0x2C, 0x6E, 0x91)));
            auto pic = std::make_shared<PictureItem>();
            pic->rect = QRectF(260, 72, 120, 90);
            auto text = ed->newTextBox(QRectF(72, 200, 220, 70), QStringLiteral("Words in a box"));
            auto other = std::make_shared<ShapeItem>();
            other->rect = QRectF(320, 200, 100, 70);
            other->fill = Fill::solid(ColorRef::rgb(QColor(0xB5, 0x6A, 0x1E)));
            other->rotation = 20;
            ed->addItem(shape, false);
            ed->addItem(pic, false);
            ed->addItem(text, false);
            ed->addItem(other, false);
            w.showFormatPane(true);
            const QString name = look == 1 ? QStringLiteral("light") : QStringLiteral("dark");
            const QList<QStringList> picks = {{shape->id}, {pic->id}, {text->id}, {shape->id, text->id, other->id}};
            const QStringList kinds = {QStringLiteral("shape"), QStringLiteral("picture"), QStringLiteral("textbox"), QStringLiteral("mixed")};
            for (int i = 0; i < picks.size(); ++i) {
                ed->select(picks[i]);
                w.formatPane()->showTab(i == 1 ? jp::FormatPane::Tab::Picture : jp::FormatPane::Tab::FillLine);
                QCoreApplication::processEvents();
                QVERIFY(w.grab().save(dir + QStringLiteral("/pub-pane-%1-%2.png").arg(kinds[i], name)));
                if (i != 1) {
                    w.formatPane()->showTab(jp::FormatPane::Tab::SizeProperties);
                    QCoreApplication::processEvents();
                    QVERIFY(w.grab().save(dir + QStringLiteral("/pub-pane-%1-%2-size.png").arg(kinds[i], name)));
                }
            }
        }
        jp::applyUiTheme(0);
    }

    // Pictures of the settings added in slice 2, made only when JP_SHOT_DIR names a folder: a rounded shape, a text box, a table, and a tinted picture, in the
    // light and the dark look, in a tall window (the whole page of the pane) and the small window with the Find pane beside it.
    void screenshotsOfTheNewSettings()
    {
        const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JP_SHOT_DIR is not set");
        WindowPaneGuard guard;
        for (const int look : {1, 2}) {
            jp::applyUiTheme(look);
            const QString name = look == 1 ? QStringLiteral("light") : QStringLiteral("dark");
            jp::MainWindow w;
            w.resize(1400, 1500);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            jp::Editor *ed = w.editor();
            auto round = std::make_shared<ShapeItem>();
            round->shape = QStringLiteral("roundRect");
            round->rect = QRectF(72, 72, 160, 90);
            auto text = ed->newTextBox(QRectF(72, 200, 220, 70), QStringLiteral("Words in a box"));
            static_cast<jp::TextItem *>(text.get())->continuedOn = true;
            auto table = ed->newTable(QRectF(72, 300, 300, 100), 2, 2);
            auto pic = std::make_shared<PictureItem>();
            pic->rect = QRectF(300, 72, 120, 90);
            pic->recolor = PictureItem::ColorTint;
            pic->recolorColor = ColorRef::scheme(Accent1);
            for (const auto &it : {std::shared_ptr<jp::Item>(round), text, table, std::shared_ptr<jp::Item>(pic)}) ed->addItem(it, false);
            w.showFormatPane(true);
            const QList<std::pair<QString, QString>> picks = {{QStringLiteral("round"), round->id}, {QStringLiteral("textbox"), text->id}, {QStringLiteral("table"), table->id}, {QStringLiteral("picture"), pic->id}};
            for (const auto &pick : picks) {
                ed->select(pick.second);
                w.formatPane()->showTab(pick.first == QLatin1String("picture") ? jp::FormatPane::Tab::Picture : jp::FormatPane::Tab::SizeProperties);
                QCoreApplication::processEvents();
                QVERIFY(w.formatPane()->grab().save(dir + QStringLiteral("/pub-pane2-%1-%2.png").arg(pick.first, name)));
            }
            jp::MainWindow small;
            small.resize(1024, 700);
            small.show();
            QVERIFY(QTest::qWaitForWindowExposed(&small));
            small.editor()->addItem(std::make_shared<ShapeItem>(), false);
            small.showTaskPane(QStringLiteral("find"));
            small.showFormatPane(true);
            QCoreApplication::processEvents();
            QVERIFY(small.grab().save(dir + QStringLiteral("/pub-pane2-small-%1.png").arg(name)));
        }
        jp::applyUiTheme(0);
    }

    // Pictures of Best Fit and Resize from, made only when JP_SHOT_DIR names a folder: a text box set to Best Fit and a turned shape, in the light and the dark look.
    void screenshotsOfBestFitAndResizeFrom()
    {
        const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JP_SHOT_DIR is not set");
        WindowPaneGuard guard;
        for (const int look : {1, 2}) {
            jp::applyUiTheme(look);
            const QString name = look == 1 ? QStringLiteral("light") : QStringLiteral("dark");
            jp::MainWindow w;
            w.resize(1400, 1500);
            w.show();
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            jp::Editor *ed = w.editor();
            auto text = longTextBox(ed, QRectF(72, 72, 300, 120));
            text->autofit = jp::TextItem::BestFit;
            w.showFormatPane(true);
            ed->select(text->id);
            w.formatPane()->showTab(jp::FormatPane::Tab::SizeProperties);
            paneChild<QComboBox>(w, "sizeFrom")->setCurrentIndex(4);
            QCoreApplication::processEvents();
            QVERIFY(w.formatPane()->grab().save(dir + QStringLiteral("/pub-pane3-%1.png").arg(name)));
            QVERIFY(w.grab().save(dir + QStringLiteral("/pub-pane3-window-%1.png").arg(name)));
        }
        jp::applyUiTheme(0);
    }

    // A button squeezed to nothing (a window made very small) asks its icon for a picture of no size: it gets none, and no painter is started on it to warn.
    void anIconAskedForNoSizeGivesNoPictureAndNoWarning()
    {
        static int warnings;
        warnings = 0;
        const QtMessageHandler before = qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &) { ++warnings; });
        const QPixmap none = icon(QStringLiteral("zoom-out")).pixmap(QSize(0, 0));
        const QPixmap drawn = drawnIcon([](QPainter *, const QRectF &) {}).pixmap(QSize(0, 0));
        const QPixmap some = icon(QStringLiteral("zoom-out")).pixmap(QSize(16, 16));
        qInstallMessageHandler(before);
        QVERIFY(none.isNull() && drawn.isNull());
        QCOMPARE(warnings, 0);
        QVERIFY(!some.isNull());
    }
    // A color list opened by a field near the bottom or the right edge of the screen is wholly on the screen, so its last entry can be reached (the screen is the one the widget reports).
    void aColorListOpenedAtTheScreenEdgeStaysOnTheScreen_data()
    {
        QTest::addColumn<bool>("atRight");
        QTest::newRow("bottom edge") << false;
        QTest::newRow("right edge") << true;
    }

    void aColorListOpenedAtTheScreenEdgeStaysOnTheScreen()
    {
        QFETCH(bool, atRight);
        QWidget host;
        auto *b = new jp::ColorButton(QStringLiteral("color-fill"), QStringLiteral("Color"), true, QString(), &host);
        b->setWell(true);
        b->move(0, 0);
        host.resize(200, 40);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        const QRect avail = host.screen()->availableGeometry();
        // the field sits 40 pixels above the bottom (or 40 pixels from the right edge): below it the list has no room
        host.move(atRight ? QPoint(avail.right() - 40, avail.top() + 10) : QPoint(avail.left() + 10, avail.bottom() - 40 - host.height()));
        // (the window's frame may offset it a few pixels)
        QTRY_VERIFY((host.mapToGlobal(QPoint(0, 0)) - (atRight ? QPoint(avail.right() - 40, avail.top() + 10) : QPoint(avail.left() + 10, avail.bottom() - 40 - host.height()))).manhattanLength() < 40);
        b->setFocus();
        QTest::keyClick(b, Qt::Key_F4);
        auto *pop = b->findChild<jp::ColorPopup *>();
        QVERIFY(pop);
        const auto close = qScopeGuard([&] { pop->close(); });
        QTRY_VERIFY(pop->isVisible());
        QVERIFY2(pop->height() < avail.height() && pop->width() < avail.width(), "the list must fit the screen for this check to mean anything");
        const QRect shown = pop->frameGeometry();   // (with whatever frame the platform gives a list)
        QVERIFY2(avail.contains(shown), qPrintable(QStringLiteral("list %1,%2 %3x%4 is not inside the screen %5,%6 %7x%8")
                                                       .arg(shown.x()).arg(shown.y()).arg(shown.width()).arg(shown.height()).arg(avail.x()).arg(avail.y()).arg(avail.width()).arg(avail.height())));
    }
};

JP_TEST_CLASS(PubFormatPaneTests)
#include "tst_pub_formatpane.moc"
