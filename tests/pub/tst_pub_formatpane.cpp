// The tests of the format pane's frame and property editors (libs/shell): the parts every app's Format pane is made of.
#include "pubhelpers.h"

#include "app/mainwindow.h"
#include "app/paneframe.h"
#include "app/propertyeditors.h"
#include "app/ribbon.h"
#include "app/settings.h"
#include "app/theme.h"
#include "canvas/canvas.h"
#include <QAbstractItemView>
#include <QAccessible>
#include <QContextMenuEvent>
#include <QFormLayout>
#include <QLineEdit>
#include <QMenu>
#include <QTemporaryDir>
#include <QTimer>
#include <QProxyStyle>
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
        const QString before = dir.filePath(QStringLiteral("before.jpub")), after = dir.filePath(QStringLiteral("after.jpub"));
        QVERIFY(w.saveTo(before, true));
        const int steps = ed->undoStack()->count();
        const bool modified = ed->isModified();
        w.showFormatPane(true);
        for (const jp::FormatPane::Tab tab : {jp::FormatPane::Tab::FillLine, jp::FormatPane::Tab::Effects, jp::FormatPane::Tab::SizeProperties}) {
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
        QCOMPARE(bytesAfter, bytesBefore);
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
};

JP_TEST_CLASS(PubFormatPaneTests)
#include "tst_pub_formatpane.moc"
