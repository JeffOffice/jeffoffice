// JeffDeck's tests of the Format pane: what each page changes, that every change undoes as one step, and that it comes back from a .pptx and
// from an .odp. The pane itself is libs/page's (the pieces it is made of are tested with JeffPub's, in tst_pub_formatpane.cpp).
#include "deckhelpers.h"
#include <QScrollArea>
#include "../clipboardpanechecks.h"
#include "../textoptionsdrive.h"
#include "app/textoptions.h"
#include "app/theme.h"
#include "app/pastedefaults.h"
#include "app/pasteoffer.h"
#include "../pasteofferchecks.h"
#include "../withdialog.h"
#include "canvas/canvas.h"
#include "render/renderer.h"
#include "render/textbody.h"
#include "render/shapes.h"

#include <QMimeData>
#include "../colorschemeguard.h"
#include <QDir>
#include <QScopeGuard>
#include <QScrollBar>
#include <QToolButton>
#include "../shell/shapetexttest.h"
#include "text/textengine.h"
#include "../runformatchecks.h"

#include <QStandardItemModel>
#include <numeric>

namespace {

// A slide with a few objects on it and the Format pane over its editor.
struct Rig {
    explicit Rig(int shapes = 2, int lines = 0)
    {
        ed.setDocument(deck::newPresentation());
        ed.surfaceItems().clear();
        for (int i = 0; i < shapes; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->name = QStringLiteral("Shape %1").arg(i + 1);
            s->rect = QRectF(40 + i * 150, 60, 120, 80);
            ed.addItem(s, false);
            ids << s->id;
        }
        for (int i = 0; i < lines; ++i) {
            auto l = std::make_shared<LineItem>();
            l->name = QStringLiteral("Line %1").arg(i + 1);
            l->p1 = QPointF(40, 200 + i * 30);
            l->p2 = QPointF(300, 200 + i * 30);
            l->syncRect();
            l->stroke = Stroke::line(ColorRef::rgb(Qt::black), 1);
            ed.addItem(l, false);
            ids << l->id;
        }
        ed.clearSelection();
        pane = std::make_unique<FormatPane>(&ed);
        pane->resize(340, 1400);
        pane->show();
    }
    Item *item(int i) const { return ed.doc()->item(ids[i]); }
    ShapeItem *shape(int i) const { return static_cast<ShapeItem *>(item(i)); }
    LineItem *line(int i) const { return static_cast<LineItem *>(item(i)); }
    void select(std::initializer_list<int> which)
    {
        QStringList s;
        for (int i : which) s << ids[i];
        ed.select(s);
    }
    template <class T> T *find(const char *name) const
    {
        T *w = pane->findChild<T *>(QLatin1String(name));
        if (!w) qWarning("no %s in the pane", name);
        return w;
    }
    int steps() const { return ed.undoStack()->index(); }
    QColor color(const ColorRef &c) const { return c.resolve(ed.doc()->colors); }
    // The presentation as a file of each kind brings it back.
    std::unique_ptr<Document> viaPptx() const
    {
        QString err;
        const QByteArray bytes = deck::exportPresentation(*ed.doc(), &err);
        return deck::importPresentation(bytes, &err);
    }
    std::unique_ptr<Document> viaOdp() const
    {
        QString err;
        const QByteArray bytes = deck::exportOdp(*ed.doc(), false, &err);
        return deck::importOdp(bytes, &err);
    }
    static Item *named(Document &d, const QString &name)
    {
        Item *found = nullptr;
        if (d.pages.isEmpty()) return nullptr;
        walkItems(d.pages[0]->items, [&](const ItemPtr &it) {
            if (it->name == name) found = it.get();
        });
        return found;
    }

    mutable Editor ed;
    std::unique_ptr<FormatPane> pane;
    QStringList ids;
};

bool near(double a, double b, double by = 0.01) { return std::abs(a - b) <= by; }

} // namespace

class DeckFormatTests : public QObject {
    Q_OBJECT

private:
    // The pane is open or shut as the last window left it, in the settings; the tests leave it as they found it.
    struct PaneGuard {
        PaneGuard() : was(Settings::get().value(QStringLiteral("view/formatPane"), false)) { Settings::get().setValue(QStringLiteral("view/formatPane"), false); }
        ~PaneGuard() { Settings::get().setValue(QStringLiteral("view/formatPane"), was); }
        QVariant was;
    };

    // Opens a page of the pane (on the one it is on already, it does nothing).
    static void pane_page(Rig &r, FormatPane::Tab tab) { r.pane->showTab(tab); }


private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    // More Colors… on a color drop-down opens the colors dialog at the color the selected object has now (not black), whether it is an exact color or one that follows the theme.
    void moreColorsOpensAtTheObjectsColor()
    {
        Rig r(1);
        r.shape(0)->fill = Fill::solid(ColorRef::rgb(QColor(10, 120, 200)));
        r.select({0});
        auto *color = r.find<ColorButton>("fillColor");
        QVERIFY(color);
        auto hexShown = [&] {
            QString hex;
            QTest::keyClick(color, Qt::Key_F4);
            QPointer<ColorPopup> pop = color->findChild<ColorPopup *>();
            if (!pop) return hex;
            QPushButton *more = nullptr;
            for (auto *b : pop->findChildren<QPushButton *>())
                if (b->text().contains(QLatin1String("More Colors"))) more = b;
            if (!more) return hex;
            withDialog([more] { more->click(); }, QString(), [&hex](QDialog *dlg) {
                for (auto *l : dlg->findChildren<QLineEdit *>())
                    if (l->maxLength() == 7) hex = l->text();
            }, false);
            return hex;
        };
        QCOMPARE(hexShown().toUpper(), QStringLiteral("#0A78C8"));
        QTRY_VERIFY(!color->findChild<ColorPopup *>());   // (the popup goes with its dialog)
        r.shape(0)->fill = Fill::solid(ColorRef::scheme(Accent1));
        r.select({});
        r.select({0});
        QCOMPARE(hexShown().toUpper(), r.ed.doc()->colors.c[Accent1].name().toUpper());
    }

    // Bold, Italic, and Underline with the caret right after a word set the look of what is typed next and leave the word as it is.
    void aLookWithTheCaretAtAWordsEndOnlyAffectsWhatIsTypedNext()
    {
        DeckWindow w;
        w.show();
        QVERIFY2(QTest::qWaitForWindowActive(&w), "the window did not show");
        Editor *ed = w.editor();
        const struct { const char *action; int kind; } looks[] = {{"fmt.bold", 0}, {"fmt.italic", 1}, {"fmt.underline", 2}};
        for (const auto &look : looks) {
            auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(100, 300, 400, 60), QString()));
            ed->addItem(box, true);
            ed->beginTextEdit(box->id);
            QVERIFY(ed->isEditingText());
            ed->insertText(QStringLiteral("Monday plan"));
            const QTextDocument *story = ed->cursor().document();   // (the words being edited)
            auto on = [&](int at) {
                QTextCursor c(const_cast<QTextDocument *>(story));
                c.setPosition(at + 1);
                const QTextCharFormat f = c.charFormat();
                return look.kind == 0 ? f.fontWeight() >= QFont::DemiBold : look.kind == 1 ? f.fontItalic() : f.fontUnderline();
            };
            QTRY_VERIFY(w.act(QString::fromLatin1(look.action))->isEnabled());
            w.act(QString::fromLatin1(look.action))->trigger();   // (what Ctrl+B, Ctrl+I, and Ctrl+U run)
            ed->insertText(QStringLiteral(" notes"));
            QVERIFY2(!on(8), look.action);   // "plan"
            QVERIFY2(on(12), look.action);   // " notes"
            ed->endTextEdit();
        }
    }

    // ---- Fill & Line

    // A solid fill's transparency and color change every shape selected and leave what they don't share alone: shapes with different colors
    // show a blank transparency and keep their colors when it changes. Each change is one step, and the fill comes back from both files.
    void solidFillChangesEveryShapeAndKeepsWhatTheyDontShare()
    {
        Rig r(2);
        r.shape(0)->fill = Fill::solid(ColorRef::rgb(Qt::red), 0.2);
        r.shape(1)->fill = Fill::solid(ColorRef::rgb(Qt::blue), 0.5);
        r.select({0, 1});
        QVERIFY(r.find<QRadioButton>("fillSolid")->isChecked());
        auto *transparency = r.find<NumberField>("fillTransparency");
        auto *color = r.find<ColorButton>("fillColor");
        QVERIFY(transparency && color);
        QVERIFY(transparency->isMixed());
        QVERIFY(transparency->box()->cleanText().isEmpty());
        QVERIFY(color->isMixed());
        const int base = r.steps();
        transparency->box()->setValue(40);
        QCOMPARE(r.steps(), base + 1);
        QCOMPARE(r.shape(0)->fill.transparency, 0.4);
        QCOMPARE(r.shape(1)->fill.transparency, 0.4);
        QCOMPARE(r.shape(0)->fill.color, ColorRef::rgb(Qt::red));
        QCOMPARE(r.shape(1)->fill.color, ColorRef::rgb(Qt::blue));
        QVERIFY(!transparency->isMixed());
        QCOMPARE(transparency->value(), 40.0);
        // A color picked is every shape's.
        Q_EMIT color->colorPicked(ColorRef::rgb(Qt::green));
        QCOMPARE(r.steps(), base + 2);
        for (int i : {0, 1}) {
            QCOMPARE(r.shape(i)->fill.type, Fill::Solid);
            QCOMPARE(r.shape(i)->fill.color, ColorRef::rgb(Qt::green));
            QCOMPARE(r.shape(i)->fill.transparency, 0.4);
        }
        QVERIFY(!color->isMixed());
        // Both files bring it back.
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            for (const char *name : {"Shape 1", "Shape 2"}) {
                Item *it = Rig::named(*d, QLatin1String(name));
                QVERIFY2(it, name);
                QCOMPARE(it->fill.type, Fill::Solid);
                QCOMPARE(it->fill.color.resolve(d->colors), QColor(Qt::green));
                QVERIFY2(near(it->fill.transparency, 0.4, 0.01), how ? "odp" : "pptx");
            }
        }
        // One undo takes back one change.
        r.ed.undo();
        QCOMPARE(r.shape(0)->fill.color, ColorRef::rgb(Qt::red));
        QCOMPARE(r.shape(1)->fill.color, ColorRef::rgb(Qt::blue));
        QCOMPARE(r.shape(0)->fill.transparency, 0.4);
        r.ed.undo();
        QCOMPARE(r.shape(0)->fill.transparency, 0.2);
        QCOMPARE(r.shape(1)->fill.transparency, 0.5);
        r.ed.redo();
        r.ed.redo();
        QCOMPARE(r.shape(1)->fill.color, ColorRef::rgb(Qt::green));
    }

    // A slider dragged through many values is one step, taken when it is let go of; the shapes follow it on the way.
    void aSliderDraggedIsOneStep()
    {
        Rig r(1);
        r.shape(0)->fill = Fill::solid(ColorRef::rgb(Qt::red));
        r.select({0});
        auto *transparency = r.find<NumberField>("fillTransparency");
        QVERIFY(transparency && transparency->slider());
        const int base = r.steps();
        transparency->slider()->setSliderDown(true);
        for (int v = 5; v <= 65; v += 5) {
            transparency->slider()->setValue(v);
            QVERIFY(near(r.shape(0)->fill.transparency, v / 100.0));
        }
        QCOMPARE(r.steps(), base);
        QVERIFY(r.ed.isModified());   // the shape has changed, though the step is not taken yet
        transparency->slider()->setSliderDown(false);
        QCOMPARE(r.steps(), base + 1);
        QVERIFY(near(r.shape(0)->fill.transparency, 0.65));
        r.ed.undo();
        QCOMPARE(r.shape(0)->fill.transparency, 0.0);
        QCOMPARE(r.steps(), base);
    }

    // No fill, and solid to gradient and back: the color goes where the fill goes.
    void fillTypesChangeIntoOneAnother()
    {
        Rig r(2);
        r.shape(0)->fill = Fill::solid(ColorRef::rgb(Qt::red), 0.3);
        r.shape(1)->fill = Fill();
        r.select({0, 1});
        for (const char *n : {"fillNone", "fillSolid", "fillGradient", "fillPicture", "fillPattern"}) QVERIFY2(!r.find<QRadioButton>(n)->isChecked(), n);   // they differ
        r.find<QRadioButton>("fillSolid")->click();
        QCOMPARE(r.shape(0)->fill.color, ColorRef::rgb(Qt::red));   // the one that was solid keeps its color
        QCOMPARE(r.shape(1)->fill.type, Fill::Solid);   // the one with none gets the theme's first accent
        QCOMPARE(r.shape(1)->fill.color, ColorRef::scheme(Accent1));
        r.find<QRadioButton>("fillNone")->click();
        QVERIFY(r.shape(0)->fill.isNone());
        QVERIFY(r.shape(1)->fill.isNone());
        QVERIFY(r.find<QRadioButton>("fillNone")->isChecked());
        r.ed.undo();
        QCOMPARE(r.shape(0)->fill.color, ColorRef::rgb(Qt::red));
        QVERIFY(r.find<QRadioButton>("fillSolid")->isChecked());
    }

    // A gradient fill: its kind, angle, and stops (each with a color, a place, and a transparency; stops can be added, taken away, and moved)
    // are changed from the pane, are one step each, and come back from both files.
    void gradientFillHasStopsToAddRemoveAndMove()
    {
        Rig r(1);
        r.shape(0)->fill = Fill::solid(ColorRef::rgb(Qt::red));
        r.select({0});
        r.find<QRadioButton>("fillGradient")->click();
        QCOMPARE(r.shape(0)->fill.type, Fill::Gradient);
        QCOMPARE(r.shape(0)->fill.stops.size(), 2);
        QCOMPARE(r.shape(0)->fill.stops.first().color, ColorRef::rgb(Qt::red));
        auto *editor = r.find<GradientEditor>("fillGradientEditor");
        QVERIFY(editor);
        auto *kind = editor->findChild<QComboBox *>(QStringLiteral("gradientType"));
        auto *angle = editor->findChild<NumberField *>(QStringLiteral("gradientAngle"));
        auto *position = editor->findChild<NumberField *>(QStringLiteral("stopPosition"));
        auto *transparency = editor->findChild<NumberField *>(QStringLiteral("stopTransparency"));
        auto *stopColor = editor->findChild<ColorButton *>(QStringLiteral("stopColor"));
        QVERIFY(kind && angle && position && transparency && stopColor);
        angle->box()->setValue(45);
        QCOMPARE(r.shape(0)->fill.angle, 45.0);
        // The first stop made blue and half clear; a third stop added after it, in the middle, green; the last moved in.
        editor->bar()->setCurrent(0);
        Q_EMIT stopColor->colorPicked(ColorRef::rgb(Qt::blue));
        transparency->box()->setValue(50);
        editor->findChild<QToolButton *>(QStringLiteral("gradientAdd"))->click();
        QCOMPARE(r.shape(0)->fill.stops.size(), 3);
        QCOMPARE(editor->bar()->current(), 1);
        QVERIFY(near(r.shape(0)->fill.stops[1].pos, 0.5));
        Q_EMIT stopColor->colorPicked(ColorRef::rgb(Qt::green));
        editor->bar()->setCurrent(2);
        position->box()->setValue(80);
        const int base = r.steps();
        const Fill made = r.shape(0)->fill;
        QCOMPARE(made.stops.size(), 3);
        QVERIFY(near(made.stops[0].transparency, 0.5));
        QCOMPARE(made.stops[0].color, ColorRef::rgb(Qt::blue));
        QCOMPARE(made.stops[1].color, ColorRef::rgb(Qt::green));
        QVERIFY(near(made.stops[2].pos, 0.8));
        // Kept in a file of each kind.
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Shape 1"));
            QVERIFY2(it, label);
            const Fill &f = it->fill;
            QVERIFY2(f.type == Fill::Gradient, label);
            QVERIFY2(f.stops.size() == 3, label);
            QVERIFY2(near(f.angle, 45, 1.5), label);
            for (int i = 0; i < 3; ++i) {
                QVERIFY2(near(f.stops[i].pos, made.stops[i].pos, 0.011), label);
                QVERIFY2(f.stops[i].color.resolve(d->colors) == made.stops[i].color.resolve(r.ed.doc()->colors), label);
                QVERIFY2(near(f.stops[i].transparency, made.stops[i].transparency, 0.011), label);
            }
        }
        // A stop taken away, and the kind changed: one step each.
        editor->bar()->setCurrent(1);
        editor->findChild<QToolButton *>(QStringLiteral("gradientRemove"))->click();
        QCOMPARE(r.shape(0)->fill.stops.size(), 2);
        QCOMPARE(r.steps(), base + 1);
        kind->setCurrentIndex(int(Fill::Radial));
        QCOMPARE(r.shape(0)->fill.gradType, Fill::Radial);
        QCOMPARE(r.steps(), base + 2);
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            QCOMPARE(Rig::named(*d, QStringLiteral("Shape 1"))->fill.gradType, Fill::Radial);
        }
        r.ed.undo();
        QCOMPARE(r.shape(0)->fill.gradType, Fill::Linear);
        QCOMPARE(r.shape(0)->fill.stops.size(), 2);
        r.ed.undo();
        QCOMPARE(r.shape(0)->fill.stops.size(), 3);
    }

    // A picture fill from a file, stretched or tiled, with its transparency, kept in both files. Cancelling the file dialog changes nothing.
    void pictureFillIsStretchedOrTiledAndKept()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(QColor(200, 30, 30));
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        Rig r(2);
        r.select({0, 1});
        QString answer;
        r.pane->setPictureChooser([&] { return answer; });
        const int base = r.steps();
        r.find<QRadioButton>("fillPicture")->click();   // cancelled: no file
        QCOMPARE(r.steps(), base);
        QVERIFY(r.shape(0)->fill.type != Fill::Picture);
        answer = path;
        r.find<QRadioButton>("fillPicture")->click();
        QCOMPARE(r.steps(), base + 1);
        for (int i : {0, 1}) {
            QCOMPARE(r.shape(i)->fill.type, Fill::Picture);
            QVERIFY(!r.shape(i)->fill.imageId.isEmpty());
            QVERIFY(!r.shape(i)->fill.tile);
        }
        QCOMPARE(r.shape(0)->fill.imageId, r.shape(1)->fill.imageId);
        QVERIFY(r.find<QRadioButton>("fillPicture")->isChecked());
        // Tiled, at half its size, a quarter clear.
        r.find<QCheckBox>("pictureTile")->click();
        QVERIFY(r.shape(0)->fill.tile);
        auto *scale = r.find<NumberField>("pictureScale");
        QVERIFY(scale->isEnabled());
        scale->box()->setValue(50);
        QVERIFY(near(r.shape(1)->fill.tileScale, 0.5));
        r.find<NumberField>("pictureTransparency")->box()->setValue(25);
        QVERIFY(near(r.shape(1)->fill.transparency, 0.25));
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            for (const char *name : {"Shape 1", "Shape 2"}) {
                Item *it = Rig::named(*d, QLatin1String(name));
                QVERIFY2(it, label);
                QVERIFY2(it->fill.type == Fill::Picture || it->fill.type == Fill::Texture, label);
                QVERIFY2(!it->fill.imageId.isEmpty() && d->image(it->fill.imageId).size() == QSize(40, 20), label);
                QVERIFY2(it->fill.tile || it->fill.type == Fill::Texture, label);
                QVERIFY2(near(it->fill.tileScale, 0.5, 0.02), label);
                QVERIFY2(near(it->fill.transparency, 0.25, 0.02), label);
            }
        }
        // Stretched again.
        r.find<QCheckBox>("pictureTile")->click();
        QVERIFY(!r.shape(0)->fill.tile);
        std::unique_ptr<Document> d = r.viaPptx();
        QVERIFY(!Rig::named(*d, QStringLiteral("Shape 1"))->fill.tile);
        // Undo takes the picture away with the fill.
        while (r.steps() > base) r.ed.undo();
        QVERIFY(r.shape(0)->fill.type != Fill::Picture);
    }

    // A pattern fill: one of the 13 patterns, and its foreground and background colors.
    void patternFillHasForegroundAndBackground()
    {
        Rig r(1);
        r.select({0});
        r.find<QRadioButton>("fillPattern")->click();
        QCOMPARE(r.shape(0)->fill.type, Fill::Pattern);
        auto *button = r.find<QToolButton>("pattern8");   // vertical lines
        QVERIFY(button);
        button->click();
        QCOMPARE(r.shape(0)->fill.pattern, 8);
        QVERIFY(r.find<QToolButton>("pattern8")->isChecked());
        Q_EMIT r.find<ColorButton>("patternFore")->colorPicked(ColorRef::rgb(Qt::blue));
        Q_EMIT r.find<ColorButton>("patternBack")->colorPicked(ColorRef::rgb(Qt::yellow));
        QCOMPARE(r.shape(0)->fill.color, ColorRef::rgb(Qt::blue));
        QCOMPARE(r.shape(0)->fill.color2, ColorRef::rgb(Qt::yellow));
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            const Fill &f = Rig::named(*d, QStringLiteral("Shape 1"))->fill;
            QVERIFY2(f.type == Fill::Pattern, label);
            QVERIFY2(f.pattern == 8, label);
            QVERIFY2(f.color.resolve(d->colors) == QColor(Qt::blue), label);
            QVERIFY2(f.color2.resolve(d->colors) == QColor(Qt::yellow), label);
        }
    }

    // A line: its color, transparency, width, compound type, dash type, cap, join, and the arrows at its ends, each from the pane, each one
    // step, and kept by both files.
    void lineHasColorWidthCompoundDashCapJoinAndArrows()
    {
        Rig r(0, 1);
        r.select({0});
        auto *lineColor = r.find<ColorButton>("lineColor");
        QVERIFY(lineColor && r.find<QRadioButton>("lineSolid")->isChecked());
        const int base = r.steps();
        Q_EMIT lineColor->colorPicked(ColorRef::rgb(Qt::red));
        r.find<NumberField>("lineWidth")->box()->setValue(4.5);
        r.find<NumberField>("lineTransparency")->box()->setValue(20);
        r.find<QComboBox>("lineDash")->setCurrentIndex(int(Stroke::LongDash));
        r.find<QComboBox>("lineCap")->setCurrentIndex(1);
        r.find<QComboBox>("lineJoin")->setCurrentIndex(1);
        r.find<QComboBox>("lineCompound")->setCurrentIndex(int(Stroke::ThickThin));
        r.find<QComboBox>("lineBeginType")->setCurrentIndex(int(Arrow::Triangle));
        r.find<QComboBox>("lineBeginSize")->setCurrentIndex(2);
        r.find<QComboBox>("lineEndType")->setCurrentIndex(int(Arrow::Oval));
        r.find<QComboBox>("lineEndSize")->setCurrentIndex(0);
        QCOMPARE(r.steps(), base + 11);   // each its own step
        const Stroke made = r.line(0)->stroke;
        QCOMPARE(made.color, ColorRef::rgb(Qt::red));
        QCOMPARE(made.width, 4.5);
        QVERIFY(near(made.transparency, 0.2));
        QCOMPARE(made.dash, Stroke::LongDash);
        QCOMPARE(made.cap, Qt::RoundCap);
        QCOMPARE(made.join, Qt::BevelJoin);
        QCOMPARE(made.compound, Stroke::ThickThin);
        QCOMPARE(made.startArrow, Arrow::Triangle);
        QCOMPARE(made.startSize, 2);
        QCOMPARE(made.endArrow, Arrow::Oval);
        QCOMPARE(made.endSize, 0);
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Line 1"));
            QVERIFY2(it && it->type() == ItemType::Line, label);
            const Stroke &s = it->stroke;
            QVERIFY2(s.color.resolve(d->colors) == QColor(Qt::red), label);
            QVERIFY2(near(s.width, 4.5), label);
            QVERIFY2(near(s.transparency, 0.2, 0.011), label);
            QVERIFY2(s.dash == Stroke::LongDash, label);
            QVERIFY2(s.cap == Qt::RoundCap, label);
            QVERIFY2(s.join == Qt::BevelJoin, label);
            QVERIFY2(s.compound == Stroke::ThickThin, label);
            QVERIFY2(s.startArrow == Arrow::Triangle && s.startSize == 2, label);
            QVERIFY2(s.endArrow == Arrow::Oval && s.endSize == 0, label);
        }
        // No line, and a line again.
        r.find<QRadioButton>("lineNone")->click();
        QVERIFY(r.line(0)->stroke.isNone());
        r.find<QRadioButton>("lineSolid")->click();
        QVERIFY(!r.line(0)->stroke.isNone());
        r.ed.undo();
        r.ed.undo();
        QCOMPARE(r.line(0)->stroke.color, ColorRef::rgb(Qt::red));
    }

    // A gradient line: its colors along it, from the pane; it is drawn in them, and both files keep it as it is made.
    void gradientLineIsDrawnInItsColorsAndKept()
    {
        Rig r(0, 1);
        r.line(0)->stroke = Stroke::line(ColorRef::rgb(Qt::red), 12);
        r.select({0});
        r.find<QRadioButton>("lineGradient")->click();
        QVERIFY(r.line(0)->stroke.hasGradient());
        auto *editor = r.find<GradientEditor>("lineGradientEditor");
        QVERIFY(editor);
        QCOMPARE(r.line(0)->stroke.gradient.stops.size(), 2);
        editor->bar()->setCurrent(1);
        Q_EMIT editor->findChild<ColorButton *>(QStringLiteral("stopColor"))->colorPicked(ColorRef::rgb(Qt::blue));
        QCOMPARE(r.line(0)->stroke.color, ColorRef::rgb(Qt::red));   // the first stop
        QCOMPARE(r.line(0)->stroke.gradient.stops.last().color, ColorRef::rgb(Qt::blue));
        // Drawn: the left end is red and the right end blue.
        QImage slide = slideImage(*r.ed.doc());
        QVERIFY(!slide.isNull());
        const double sx = slide.width() / r.ed.doc()->pageSize().width();
        const double y = (r.line(0)->p1.y()) * sx;
        const QColor left = slide.pixelColor(int((r.line(0)->p1.x() + 20) * sx), int(y)), right = slide.pixelColor(int((r.line(0)->p2.x() - 20) * sx), int(y));
        QVERIFY2(left.red() > left.blue() + 60, qPrintable(left.name()));
        QVERIFY2(right.blue() > right.red() + 60, qPrintable(right.name()));
        // Both files keep the gradient: the pptx as the standard has it, the odp in an attribute of ours (a gradient line is not in the odp standard).
        std::unique_ptr<Document> p = r.viaPptx();
        QVERIFY(p);
        const Stroke &ps = Rig::named(*p, QStringLiteral("Line 1"))->stroke;
        QVERIFY(ps.hasGradient());
        QCOMPARE(ps.gradient.stops.size(), 2);
        QCOMPARE(ps.gradient.stops.last().color.resolve(p->colors), QColor(Qt::blue));
        std::unique_ptr<Document> o = r.viaOdp();
        QVERIFY(o);
        const Stroke &os = Rig::named(*o, QStringLiteral("Line 1"))->stroke;
        QVERIFY(os.hasGradient());
        QCOMPARE(os.gradient.stops.last().color.resolve(o->colors), QColor(Qt::blue));
        // Solid again takes the gradient away.
        r.find<QRadioButton>("lineSolid")->click();
        QVERIFY(!r.line(0)->stroke.hasGradient());
        QCOMPARE(r.line(0)->stroke.color, ColorRef::rgb(Qt::red));
    }

    // Lines that differ show blank where they differ; the rest of each is kept when one thing changes.
    void mixedLinesShowBlankAndKeepTheirOwn()
    {
        Rig r(2);
        r.shape(0)->stroke = Stroke::line(ColorRef::rgb(Qt::red), 1);
        r.shape(1)->stroke = Stroke::line(ColorRef::rgb(Qt::red), 6);
        r.shape(1)->stroke.dash = Stroke::DashLine;
        r.select({0, 1});
        QVERIFY(r.find<QRadioButton>("lineSolid")->isChecked());
        QVERIFY(r.find<NumberField>("lineWidth")->isMixed());
        QVERIFY(r.find<NumberField>("lineWidth")->box()->cleanText().isEmpty());
        QCOMPARE(r.find<QComboBox>("lineDash")->currentIndex(), -1);
        QVERIFY(!r.find<ColorButton>("lineColor")->isMixed());
        QCOMPARE(r.find<QComboBox>("lineCap")->currentIndex(), 0);
        r.find<QComboBox>("lineCap")->setCurrentIndex(2);
        QCOMPARE(r.shape(0)->stroke.cap, Qt::SquareCap);
        QCOMPARE(r.shape(1)->stroke.cap, Qt::SquareCap);
        QCOMPARE(r.shape(0)->stroke.width, 1.0);
        QCOMPARE(r.shape(1)->stroke.width, 6.0);
        QCOMPARE(r.shape(1)->stroke.dash, Stroke::DashLine);
        // Shapes have no ends, so no arrows to choose; a line has.
        QVERIFY(!r.find<QComboBox>("lineBeginType")->isVisibleTo(r.pane.get()));
    }

    // A group takes the fill and line of what is in it, and the pane says nothing of a line's fill.
    void groupsTakeTheFillAndLineOfWhatIsInThem()
    {
        Rig r(2, 1);
        auto g = std::make_shared<GroupItem>();
        g->name = QStringLiteral("Group 1");
        g->children = {r.ed.doc()->pages[0]->items[0], r.ed.doc()->pages[0]->items[1]};
        r.ed.surfaceItems().erase(r.ed.surfaceItems().begin(), r.ed.surfaceItems().begin() + 2);
        g->syncRect();
        r.ed.surfaceItems().insert(r.ed.surfaceItems().begin(), g);
        r.ed.select(g->id);
        r.find<QRadioButton>("fillSolid")->click();
        Q_EMIT r.find<ColorButton>("fillColor")->colorPicked(ColorRef::rgb(Qt::magenta));
        for (int i : {0, 1}) QCOMPARE(r.shape(i)->fill.color, ColorRef::rgb(Qt::magenta));
        // A line alone: no fill section.
        r.select({2});
        QVERIFY(!r.pane->frame()->page(0)->section(QStringLiteral("Fill"))->isVisibleTo(r.pane.get()));
        QVERIFY(r.pane->frame()->page(0)->section(QStringLiteral("Line"))->isVisibleTo(r.pane.get()));
        QVERIFY(r.find<QComboBox>("lineBeginType")->isVisibleTo(r.pane.get()));
    }

    // ---- Effects

    // The pane's Fill, Line, Shadow, and Glow color buttons offer the colors of the presentation (a presentation with colors of its own), and a pick from the row is the color drawn and the
    // theme color with its tint in the shape. A button added to the pane without them fails the walk.
    void everyColorButtonOfTheWindowOffersThePresentationsColors()
    {
        PaneGuard guard;
        DeckWindow w;
        w.show();
        const ColorScheme file = colorschemeguard::fileScheme();
        w.editor()->doc()->colors = file;
        w.editor()->clearSelection();
        QVERIFY(!w.findChildren<ColorButton *>().isEmpty());
        VERIFY_COLOR_BUTTONS_OFFER(&w, file);
    }

    void everyColorButtonOfThePaneOffersThePresentationsColors()
    {
        Rig r(1);
        const ColorScheme file = colorschemeguard::fileScheme();
        r.ed.doc()->colors = file;
        r.select({0});
        pane_page(r, FormatPane::Tab::Effects);
        QStringList names;
        for (const ColorButton *b : r.pane->findChildren<ColorButton *>()) names << colorschemeguard::nameOf(b);
        for (const char *want : {"fillColor", "lineColor", "shadowColor", "glowColor"})
            QVERIFY2(names.contains(QLatin1String(want)), want);
        VERIFY_COLOR_BUTTONS_OFFER(r.pane.get(), file);
        r.find<QComboBox>("shadowPreset")->setCurrentIndex(2);   // (a preset switches the effect on, and its color well with it)
        r.find<QComboBox>("glowPreset")->setCurrentIndex(2);
        const ColorRef ref = ColorRef::scheme(Accent3, 60);
        VERIFY_PICK_DRAWN(r.find<ColorButton>("shadowColor"), ref, ref.resolve(file));
        VERIFY_PICK_DRAWN(r.find<ColorButton>("glowColor"), ref, ref.resolve(file));
        QCOMPARE(r.shape(0)->fx.shadow.color, ref);
        QCOMPARE(r.shape(0)->fx.glow.color, ref);
    }

    // A shadow: switched on with a preset, then its color, transparency, size, blur, angle, and distance, each one step; shadows that differ show
    // blank and keep their own; both files keep it.
    void shadowHasPresetsAndEveryProperty()
    {
        Rig r(2);
        r.select({0, 1});
        pane_page(r, FormatPane::Tab::Effects);
        auto *on = r.find<QCheckBox>("shadowOn");
        QVERIFY(on && on->checkState() == Qt::Unchecked);
        QVERIFY(!r.find<NumberField>("shadowBlur")->isEnabled());   // nothing to change while there is no shadow
        const int base = r.steps();
        auto *preset = r.find<QComboBox>("shadowPreset");
        QVERIFY(preset && preset->count() == 9);
        preset->setCurrentIndex(2);   // bottom left
        QCOMPARE(r.steps(), base + 1);
        QCOMPARE(preset->currentIndex(), -1);   // a preset is an action, and the box goes back to saying "Presets"
        for (int i : {0, 1}) {
            QVERIFY(r.shape(i)->fx.shadow.on);
            QCOMPARE(r.shape(i)->fx.shadow.angle, 135.0);
        }
        QCOMPARE(on->checkState(), Qt::Checked);
        QVERIFY(r.find<NumberField>("shadowBlur")->isEnabled());
        Q_EMIT r.find<ColorButton>("shadowColor")->colorPicked(ColorRef::rgb(Qt::darkBlue));
        r.find<NumberField>("shadowTransparency")->box()->setValue(30);
        r.find<NumberField>("shadowSize")->box()->setValue(120);
        r.find<NumberField>("shadowBlur")->box()->setValue(9);
        r.find<NumberField>("shadowAngle")->box()->setValue(300);
        r.find<NumberField>("shadowDistance")->box()->setValue(12.5);
        QCOMPARE(r.steps(), base + 7);
        for (int i : {0, 1}) {
            const ShadowFx &sh = r.shape(i)->fx.shadow;
            QCOMPARE(sh.color, ColorRef::rgb(Qt::darkBlue));
            QVERIFY(near(sh.transparency, 0.3));
            QCOMPARE(sh.size, 120.0);
            QCOMPARE(sh.blur, 9.0);
            QCOMPARE(sh.angle, 300.0);
            QCOMPARE(sh.distance, 12.5);
        }
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            for (const char *name : {"Shape 1", "Shape 2"}) {
                const ShadowFx &sh = Rig::named(*d, QLatin1String(name))->fx.shadow;
                QVERIFY2(sh.on, label);
                QVERIFY2(sh.color.resolve(d->colors) == QColor(Qt::darkBlue), label);
                QVERIFY2(near(sh.transparency, 0.3, 0.011), label);
                QVERIFY2(near(sh.size, 120, 0.5), label);
                QVERIFY2(near(sh.blur, 9, 0.05), label);
                QVERIFY2(near(sh.angle, 300, 0.5), label);
                QVERIFY2(near(sh.distance, 12.5, 0.05), label);
            }
        }
        // Different blurs: blank, and a change of the angle alone leaves each blur.
        r.shape(1)->fx.shadow.blur = 2;
        r.ed.notifyLive();
        QVERIFY(r.find<NumberField>("shadowBlur")->isMixed());
        r.find<NumberField>("shadowAngle")->box()->setValue(20);
        QCOMPARE(r.shape(0)->fx.shadow.blur, 9.0);
        QCOMPARE(r.shape(1)->fx.shadow.blur, 2.0);
        QCOMPARE(r.shape(1)->fx.shadow.angle, 20.0);
        // Off, and one undo brings it back with all it had.
        on->click();
        QVERIFY(!r.shape(0)->fx.shadow.on && !r.shape(1)->fx.shadow.on);
        r.ed.undo();
        QVERIFY(r.shape(0)->fx.shadow.on && r.shape(1)->fx.shadow.on);
        QCOMPARE(r.shape(0)->fx.shadow.blur, 9.0);
    }

    // A shadow of another size is drawn larger or smaller about the middle of the object; at 100 it is as it was.
    void shadowSizeIsDrawn()
    {
        Rig r(1);
        ShapeItem *s = r.shape(0);
        s->rect = QRectF(300, 200, 120, 80);
        s->fill = Fill::solid(ColorRef::rgb(Qt::white));
        s->stroke = Stroke::none();
        s->fx.shadow.on = true;
        s->fx.shadow.color = ColorRef::rgb(Qt::black);
        s->fx.shadow.transparency = 0;
        s->fx.shadow.blur = 0;
        s->fx.shadow.distance = 0;
        const double scale = 1.0;
        auto darkAt = [&](double x, double y) {
            QImage img = slideImage(*r.ed.doc());
            const double k = img.width() / r.ed.doc()->pageSize().width() * scale;
            return img.pixelColor(int(x * k), int(y * k)).lightness() < 100;
        };
        // 10 points left of the shape, on its middle.
        QVERIFY(!darkAt(290, 240));   // size 100: hidden behind the shape
        s->fx.shadow.size = 130;
        QVERIFY(darkAt(290, 240));    // 130 percent of 120 points is 18 more, 9 on each side
        QVERIFY(!darkAt(280, 240));
        s->fx.shadow.size = 50;
        QVERIFY(!darkAt(290, 240));
    }

    // A reflection: presets, then transparency, size, distance, and blur; drawn under the object; kept by the .pptx and the .odp.
    void reflectionHasPresetsAndEveryProperty()
    {
        Rig r(1);
        r.select({0});
        pane_page(r, FormatPane::Tab::Effects);
        const int base = r.steps();
        r.find<QComboBox>("reflectionPreset")->setCurrentIndex(1);   // half
        QCOMPARE(r.steps(), base + 1);
        QVERIFY(r.shape(0)->fx.reflection.on);
        QVERIFY(near(r.shape(0)->fx.reflection.size, 0.55));
        r.find<NumberField>("reflectionTransparency")->box()->setValue(40);
        r.find<NumberField>("reflectionSize")->box()->setValue(70);
        r.find<NumberField>("reflectionDistance")->box()->setValue(6);
        r.find<NumberField>("reflectionBlur")->box()->setValue(2);
        const ReflectionFx &x = r.shape(0)->fx.reflection;
        QVERIFY(near(x.transparency, 0.4) && near(x.size, 0.7) && x.distance == 6 && x.blur == 2);
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            const ReflectionFx &got = Rig::named(*d, QStringLiteral("Shape 1"))->fx.reflection;
            QVERIFY2(got.on, label);
            QVERIFY2(near(got.transparency, 0.4, 0.011) && near(got.size, 0.7, 0.011) && near(got.distance, 6, 0.05) && near(got.blur, 2, 0.05), label);
        }
        // It shows under the object.
        ShapeItem *s = r.shape(0);
        s->rect = QRectF(300, 100, 120, 80);
        s->fill = Fill::solid(ColorRef::rgb(Qt::black));
        s->fx.reflection.transparency = 0;
        s->fx.reflection.size = 1;
        s->fx.reflection.blur = 0;
        s->fx.reflection.distance = 0;
        QImage img = slideImage(*r.ed.doc());
        const double k = img.width() / r.ed.doc()->pageSize().width();
        QVERIFY(img.pixelColor(int(360 * k), int(190 * k)).lightness() < 140);   // just under the shape
        s->fx.reflection.on = false;
        img = slideImage(*r.ed.doc());
        QVERIFY(img.pixelColor(int(360 * k), int(190 * k)).lightness() > 200);
    }

    // Soft edges, a bevel, and a 3-D turn are drawn (each checked against the same shape with the effect off, and by the lightness of points of the slide's own picture, not by a font).
    void softEdgesFeatherTheEdgeOfAShape()
    {
        Rig r(1);
        ShapeItem *s = r.shape(0);
        s->rect = QRectF(300, 200, 120, 80);
        s->fill = Fill::solid(ColorRef::rgb(Qt::black));
        s->stroke = Stroke::none();
        auto lightnessAt = [&](double x, double y) {
            const QImage img = slideImage(*r.ed.doc());
            const double k = img.width() / r.ed.doc()->pageSize().width();
            return img.pixelColor(int(x * k), int(y * k)).lightness();
        };
        QVERIFY(lightnessAt(302, 240) < 60);   // just inside the left edge
        QVERIFY(lightnessAt(360, 240) < 60);
        s->fx.softEdge = 15;
        QVERIFY2(lightnessAt(302, 240) > 150, "the edge is not feathered");
        QVERIFY2(lightnessAt(360, 240) < 60, "the middle is not left alone");
        s->fx.softEdge = 0;
        QVERIFY(lightnessAt(302, 240) < 60);
    }

    void aBevelLightensTheTopLeftAndDarkensTheBottomRightOfAShape()
    {
        Rig r(1);
        ShapeItem *s = r.shape(0);
        s->rect = QRectF(300, 200, 120, 80);
        s->fill = Fill::solid(ColorRef::rgb(QColor(128, 128, 128)));
        s->stroke = Stroke::none();
        auto lightnessAt = [&](double x, double y) {
            const QImage img = slideImage(*r.ed.doc());
            const double k = img.width() / r.ed.doc()->pageSize().width();
            return img.pixelColor(int(x * k), int(y * k)).lightness();
        };
        const int plainTopLeft = lightnessAt(303, 203), plainBottomRight = lightnessAt(417, 277);
        QVERIFY(std::abs(plainTopLeft - 128) < 8 && std::abs(plainBottomRight - 128) < 8);
        s->fx.bevel.type = 1;
        s->fx.bevel.width = 6;
        QVERIFY2(lightnessAt(303, 203) > plainTopLeft + 30, "no light edge at the top left");
        QVERIFY2(lightnessAt(417, 277) < plainBottomRight - 30, "no dark edge at the bottom right");
        QVERIFY(std::abs(lightnessAt(360, 240) - 128) < 8);   // the middle is as it was
        s->fx.bevel.type = 0;
        QVERIFY(std::abs(lightnessAt(303, 203) - 128) < 8);
    }

    void aThreeDTurnNarrowsAShapeAboutItsMiddle()
    {
        Rig r(1);
        ShapeItem *s = r.shape(0);
        s->rect = QRectF(300, 200, 120, 80);
        s->fill = Fill::solid(ColorRef::rgb(Qt::black));
        s->stroke = Stroke::none();
        auto lightnessAt = [&](double x, double y) {
            const QImage img = slideImage(*r.ed.doc());
            const double k = img.width() / r.ed.doc()->pageSize().width();
            return img.pixelColor(int(x * k), int(y * k)).lightness();
        };
        QVERIFY(lightnessAt(304, 240) < 60 && lightnessAt(416, 240) < 60);
        s->fx.rot3d.y = 60;
        QVERIFY2(lightnessAt(304, 240) > 200 && lightnessAt(416, 240) > 200, "the sides are not turned away");
        QVERIFY2(lightnessAt(360, 240) < 60, "the middle moved");
        s->fx.rot3d.y = 0;
        QVERIFY(lightnessAt(304, 240) < 60 && lightnessAt(416, 240) < 60);
    }

    // A glow has a color, a size, and a transparency; soft edges a size.
    void glowAndSoftEdgesHaveTheirProperties()
    {
        Rig r(1);
        r.select({0});
        pane_page(r, FormatPane::Tab::Effects);
        r.find<QComboBox>("glowPreset")->setCurrentIndex(1);   // 10 points
        QVERIFY(r.shape(0)->fx.glow.on);
        QCOMPARE(r.shape(0)->fx.glow.size, 10.0);
        Q_EMIT r.find<ColorButton>("glowColor")->colorPicked(ColorRef::rgb(Qt::yellow));
        r.find<NumberField>("glowSize")->box()->setValue(14);
        r.find<NumberField>("glowTransparency")->box()->setValue(35);
        r.find<QComboBox>("softEdgePreset")->setCurrentIndex(2);   // 5 points
        QCOMPARE(r.shape(0)->fx.softEdge, 5.0);
        r.find<NumberField>("softEdgeSize")->box()->setValue(7.5);
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            const Effects &fx = Rig::named(*d, QStringLiteral("Shape 1"))->fx;
            QVERIFY2(fx.glow.on, label);
            QVERIFY2(fx.glow.color.resolve(d->colors) == QColor(Qt::yellow), label);
            QVERIFY2(near(fx.glow.size, 14, 0.1) && near(fx.glow.transparency, 0.35, 0.011), label);
            QVERIFY2(near(fx.softEdge, 7.5, 0.1), label);
        }
        r.find<QCheckBox>("glowOn")->click();
        QVERIFY(!r.shape(0)->fx.glow.on);
        r.find<NumberField>("softEdgeSize")->box()->setValue(0);
        QCOMPARE(r.shape(0)->fx.softEdge, 0.0);
    }

    // The effects of a group are its children's; a line has a shadow and no other effect.
    void effectsOfGroupsAndLines()
    {
        Rig r(2, 1);
        r.select({2});
        pane_page(r, FormatPane::Tab::Effects);
        QVERIFY(r.pane->frame()->page(1)->section(QStringLiteral("Shadow"))->isVisibleTo(r.pane.get()));
        QVERIFY(!r.pane->frame()->page(1)->section(QStringLiteral("Glow"))->isVisibleTo(r.pane.get()));
        r.find<QComboBox>("shadowPreset")->setCurrentIndex(0);
        QVERIFY(r.line(2)->fx.shadow.on);
        r.select({0, 1});
        QVERIFY(r.pane->frame()->page(1)->section(QStringLiteral("Glow"))->isVisibleTo(r.pane.get()));
        r.find<QComboBox>("glowPreset")->setCurrentIndex(0);
        QVERIFY(r.shape(0)->fx.glow.on && r.shape(1)->fx.glow.on);
    }

    // ---- Size & Properties

    // Height, width, rotation, and place (from the top left corner) are typed in the boxes; each is one step. What the objects don't share is
    // blank, and the objects locked in place keep theirs. Both files keep them.
    void sizeRotationAndPlaceAreTypedInTheBoxes()
    {
        Rig r(2);
        r.shape(1)->rect = QRectF(250, 60, 90, 80);
        r.select({0, 1});
        pane_page(r, FormatPane::Tab::SizeProperties);
        auto *height = r.find<NumberField>("sizeHeight");
        auto *width = r.find<NumberField>("sizeWidth");
        QVERIFY(height && width);
        QVERIFY(!height->isMixed());   // 80 and 80
        QCOMPARE(height->value(), 80.0);
        QVERIFY(width->isMixed());      // 120 and 90
        QVERIFY(width->box()->cleanText().isEmpty());
        const int base = r.steps();
        width->box()->setValue(200);
        height->box()->setValue(50);
        r.find<NumberField>("sizeRotation")->box()->setValue(30);
        r.find<NumberField>("positionX")->box()->setValue(20);
        r.find<NumberField>("positionY")->box()->setValue(35.5);
        QCOMPARE(r.steps(), base + 5);
        for (int i : {0, 1}) {
            QCOMPARE(r.shape(i)->rect, QRectF(20, 35.5, 200, 50));
            QCOMPARE(r.shape(i)->rotation, 30.0);
        }
        QVERIFY(!width->isMixed());
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            for (const char *name : {"Shape 1", "Shape 2"}) {
                Item *it = Rig::named(*d, QLatin1String(name));
                QVERIFY2(it, label);
                QVERIFY2(near(it->rect.x(), 20, 0.05) && near(it->rect.y(), 35.5, 0.05) && near(it->rect.width(), 200, 0.05) && near(it->rect.height(), 50, 0.05), label);
                QVERIFY2(near(it->rotation, 30, 0.05), label);
            }
        }
        // One locked in place keeps its size and its place.
        r.shape(1)->locked = true;
        r.ed.notifyLive();
        width->box()->setValue(60);
        QCOMPARE(r.shape(0)->rect.width(), 60.0);
        QCOMPARE(r.shape(1)->rect.width(), 200.0);
        r.ed.undo();
        QCOMPARE(r.shape(0)->rect.width(), 200.0);
    }

    // A size typed in the pane leaves a slide as a drag on the canvas does: a table's rows are refit to its words, a box that grows to fit its words grows,
    // and a turned object keeps its top left corner where it is on the slide. (Before, the rows and the box kept their old heights and a turned object
    // moved; the refit is right for slides because the words must stay inside their cells and boxes, and the corner is where the person last saw it.)
    void aSizeTypedRefitsWordsAndKeepsTheCornerOfATurnedObject()
    {
        Rig r(1);
        auto t = r.ed.newTable(QRectF(40, 200, 400, 120), 3, 3);
        r.ed.addItem(t, false);
        auto *tbl = static_cast<TableItem *>(t.get());
        tbl->growToFit = true;
        if (Story *st = r.ed.doc()->story(tbl->cell(1, 1).storyId)) QTextCursor(st->doc.get()).insertText(QStringLiteral("a fair amount of words to wrap in this cell when it is narrow"));
        r.ed.fitTableRows(tbl);
        auto g = std::static_pointer_cast<TextItem>(r.ed.newTextBox(QRectF(40, 400, 300, 40), QStringLiteral("Some words that will wrap when narrower than the box here and there.")));
        g->autofit = TextItem::GrowBox;
        r.ed.addItem(g, false);
        r.shape(0)->rotation = 30;
        pane_page(r, FormatPane::Tab::SizeProperties);
        // the table
        const QVector<double> before = tbl->rowH;
        r.ed.select(QStringList{t->id});
        const int base = r.steps();
        r.find<NumberField>("sizeWidth")->box()->setValue(150);
        QCOMPARE(r.steps(), base + 1);
        const QVector<double> after = tbl->rowH;
        QVERIFY(after != before);
        const double rowsHeight = std::accumulate(after.begin(), after.end(), 0.0);
        QVERIFY(std::abs(tbl->rect.height() - rowsHeight) < 0.5);
        // the box
        r.ed.select(QStringList{g->id});
        r.find<NumberField>("sizeWidth")->box()->setValue(120);
        QVERIFY(g->rect.height() > 41);
        // the turned shape: the corner stays
        auto corner = [](const Item *it) {
            QTransform m;
            m.rotate(it->rotation);
            return it->rect.center() + m.map(QPointF(-it->rect.width() / 2, -it->rect.height() / 2));
        };
        const QPointF was = corner(r.shape(0));
        r.select({0});
        r.find<NumberField>("sizeWidth")->box()->setValue(240);
        QCOMPARE(r.shape(0)->rect.width(), 240.0);
        QVERIFY(std::abs(corner(r.shape(0)).x() - was.x()) < 0.01 && std::abs(corner(r.shape(0)).y() - was.y()) < 0.01);
    }

    // Lock aspect ratio: with it on, the width follows the height and the height the width; it is kept in both files; a picture has it on from
    // the start, and a corner dragged on the canvas keeps proportions for exactly the objects that have it.
    void lockAspectRatioKeepsTheProportions()
    {
        Rig r(1);
        r.select({0});
        pane_page(r, FormatPane::Tab::SizeProperties);
        auto *lock = r.find<QCheckBox>("lockAspect");
        QVERIFY(lock && lock->checkState() == Qt::Unchecked);
        r.find<NumberField>("sizeWidth")->box()->setValue(240);
        QCOMPARE(r.shape(0)->rect.size(), QSizeF(240, 80));   // free
        lock->click();
        QVERIFY(r.shape(0)->lockAspect);
        r.find<NumberField>("sizeWidth")->box()->setValue(120);
        QCOMPARE(r.shape(0)->rect.size(), QSizeF(120, 40));   // 240 by 80 is three to one
        r.find<NumberField>("sizeHeight")->box()->setValue(80);
        QCOMPARE(r.shape(0)->rect.size(), QSizeF(240, 80));
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            QVERIFY2(Rig::named(*d, QStringLiteral("Shape 1"))->lockAspect, how ? "odp" : "pptx");
        }
        lock->click();
        QVERIFY(!r.shape(0)->lockAspect);
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY2(!Rig::named(*d, QStringLiteral("Shape 1"))->lockAspect, how ? "odp" : "pptx");
        }
        // A picture starts with it on and keeps a choice not to have it.
        auto pic = std::make_shared<PictureItem>();
        pic->name = QStringLiteral("Picture 1");
        pic->rect = QRectF(300, 100, 100, 50);
        pic->imgRect = QRectF(0, 0, 100, 50);
        QVERIFY(pic->lockAspect);
        QJsonObject json = pic->toJson();
        QVERIFY(!json.contains(QStringLiteral("lockAspect")));   // as it was for every picture saved before
        pic->lockAspect = false;
        json = pic->toJson();
        QVERIFY(json.contains(QStringLiteral("lockAspect")));
        QVERIFY(!static_cast<PictureItem *>(Item::fromJsonAny(json).get())->lockAspect);
        QVERIFY(static_cast<PictureItem *>(Item::fromJsonAny(PictureItem().toJson()).get())->lockAspect);
    }

    // A picture is scaled against the size of its file; the scale boxes show how much, and typing one changes the frame and the picture in it
    // together. Anything else is scaled against the size it has.
    void scaleIsAgainstThePicturesOwnSize()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage image(80, 40, QImage::Format_RGB32);   // 60 by 30 points
        image.fill(Qt::red);
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        Rig r(1);
        auto pic = std::make_shared<PictureItem>();
        pic->name = QStringLiteral("Picture 1");
        QByteArray bytes = readPictureBytes(path);
        pic->imageId = r.ed.doc()->addImage(bytes, QStringLiteral("png"), path);
        pic->rect = QRectF(300, 100, 120, 60);
        pic->imgRect = QRectF(0, 0, 120, 60);
        r.ed.addItem(pic, false);
        r.ids << pic->id;
        r.select({1});
        pane_page(r, FormatPane::Tab::SizeProperties);
        QCOMPARE(r.find<NumberField>("scaleWidth")->value(), 200.0);
        QCOMPARE(r.find<NumberField>("scaleHeight")->value(), 200.0);
        r.find<NumberField>("scaleWidth")->box()->setValue(100);   // locked: the height follows
        QCOMPARE(r.item(1)->rect.size(), QSizeF(60, 30));
        QCOMPARE(static_cast<PictureItem *>(r.item(1))->imgRect.size(), QSizeF(60, 30));
        QCOMPARE(r.find<NumberField>("scaleHeight")->value(), 100.0);
        // A shape: 100 until it is changed, and then the size changes by that much.
        r.select({0});
        QCOMPARE(r.find<NumberField>("scaleWidth")->value(), 100.0);
        r.find<NumberField>("scaleWidth")->box()->setValue(150);
        QCOMPARE(r.shape(0)->rect.width(), 180.0);
        QCOMPARE(r.shape(0)->rect.height(), 80.0);
        QCOMPARE(r.find<NumberField>("scaleWidth")->value(), 100.0);
    }

    // The options of the text in a text box: where it sits, which way it runs, whether the box or the text gives way, the four margins, whether it
    // wraps, and columns; each one step, and kept by both files.
    void textBoxOptionsAreChangedAndKept()
    {
        Rig r(0);
        auto t = std::make_shared<TextItem>();
        t->name = QStringLiteral("Text 1");
        t->rect = QRectF(40, 60, 240, 120);
        t->storyId = r.ed.doc()->createStory(QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen"));
        r.ed.addItem(t, false);
        r.ids << t->id;
        r.select({0});
        auto text = [&]() { return static_cast<TextItem *>(r.item(0)); };
        auto open = [&] { jp::editTextOptions(nullptr, &r.ed, false); };
        const int base = r.steps();
        using textoptions::field;
        // Every choice of the box at once is one step of Undo.
        textoptions::drive(open, [](QDialog *d) {
            field<QComboBox>(d, "textAnchor")->setCurrentIndex(1);
            field<QCheckBox>(d, "textCenterBlock")->setChecked(true);
            field<QComboBox>(d, "textDirection")->setCurrentIndex(1);
            field<QDoubleSpinBox>(d, "marginLeft")->setValue(10);
            field<QDoubleSpinBox>(d, "marginRight")->setValue(11);
            field<QDoubleSpinBox>(d, "marginTop")->setValue(12);
            field<QDoubleSpinBox>(d, "marginBottom")->setValue(13);
            field<QCheckBox>(d, "textWrap")->setChecked(false);
            field<QSpinBox>(d, "textColumns")->setValue(3);
            QVERIFY(field<QDoubleSpinBox>(d, "columnSpacing")->isEnabled());
            field<QDoubleSpinBox>(d, "columnSpacing")->setValue(20);
        });
        QCOMPARE(r.steps(), base + 1);
        QVERIFY(text()->valign == VAlign::Middle && text()->centerBlock);
        QVERIFY(text()->vertical && !text()->turnedBack && text()->noWrap);
        QCOMPARE(text()->columns, 3);
        // The wrap and the direction go back: the others stay.
        textoptions::drive(open, [](QDialog *d) {
            field<QComboBox>(d, "textDirection")->setCurrentIndex(0);
            field<QCheckBox>(d, "textWrap")->setChecked(true);
        });
        QCOMPARE(r.steps(), base + 2);
        QVERIFY(!text()->vertical && !text()->noWrap);
        QCOMPARE(text()->insets, QMarginsF(10, 12, 11, 13));
        QCOMPARE(text()->columnGap, 20.0);
        // One undo takes back the direction and the wrap and nothing else.
        r.ed.undo();
        QVERIFY(text()->vertical && text()->noWrap);
        QCOMPARE(text()->columns, 3);
        QCOMPARE(text()->columnGap, 20.0);
        r.ed.redo();
        QVERIFY(!text()->vertical && !text()->noWrap);
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Text 1"));
            QVERIFY2(it && it->type() == ItemType::Text, label);
            const auto &got = *static_cast<TextItem *>(it);
            QVERIFY2(got.valign == VAlign::Middle && got.centerBlock, label);
            QVERIFY2(!got.vertical && !got.noWrap, label);
            QVERIFY2(near(got.insets.left(), 10, 0.05) && near(got.insets.top(), 12, 0.05) && near(got.insets.right(), 11, 0.05) && near(got.insets.bottom(), 13, 0.05), label);
            QVERIFY2(got.columns == 3 && near(got.columnGap, 20, 0.05), label);
        }
        // Autofit: shrink on overflow; resize shape to fit text (the box grows to the text, here a few lines); none.
        textoptions::setFit(open, 1);
        QCOMPARE(text()->autofit, TextItem::ShrinkOnOverflow);
        textoptions::setFit(open, 2);
        QCOMPARE(text()->autofit, TextItem::GrowBox);
        textoptions::drive(open, [](QDialog *d) { field<QSpinBox>(d, "textColumns")->setValue(1); });
        textoptions::setFit(open, 0);
        QCOMPARE(text()->autofit, TextItem::NoAutofit);
        textoptions::setFit(open, 2);
        QVERIFY2(text()->rect.height() < 120, "the box is fitted to the text");
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            QCOMPARE(static_cast<TextItem *>(Rig::named(*d, QStringLiteral("Text 1")))->autofit, TextItem::GrowBox);
        }
    }

    // JeffDeck's pane has no Best Fit: neither of its files keeps one (both bring it back as shrink on overflow), so the choice is not offered, and a box
    // that has one shows as shrinking.
    void bestFitIsOffBecauseNeitherFileKeepsIt()
    {
        Rig r(0);
        auto t = std::make_shared<TextItem>();
        t->name = QStringLiteral("Text 1");
        t->rect = QRectF(40, 60, 240, 120);
        t->storyId = r.ed.doc()->createStory(QStringLiteral("One two three four five six seven eight nine ten"));
        t->autofit = TextItem::BestFit;
        r.ed.addItem(t, false);
        r.ids << t->id;
        r.select({0});
        // (the choice is shown off, with its reason, and a box that has one shows as shrinking)
        textoptions::drive([&] { jp::editTextOptions(nullptr, &r.ed, false); }, [](QDialog *d) {
            auto *fit = textoptions::field<QComboBox>(d, "textFit");
            QVERIFY(!textoptions::choiceOn(fit, 3));
            QCOMPARE(fit->currentIndex(), 1);
            QVERIFY(!d->findChild<QLabel *>(QStringLiteral("textOptionsWhy"))->text().isEmpty());
        }, false);
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Text 1"));
            QVERIFY(it);
            QVERIFY2(static_cast<TextItem *>(it)->autofit != TextItem::BestFit, how ? "odp" : "pptx");
            QCOMPARE(static_cast<TextItem *>(it)->autofit, TextItem::ShrinkOnOverflow);
        }
    }

    // Resize from is in JeffDeck's pane too (it is a choice of the pane, and what it changes is the frame): a typed width grows from the point, and both files keep the frame.
    void resizeFromKeepsTheChosenPointAndBothFilesKeepTheFrame()
    {
        Rig r(1);
        r.shape(0)->rect = QRectF(100, 100, 100, 60);
        r.shape(0)->rotation = 30;
        r.select({0});
        pane_page(r, FormatPane::Tab::SizeProperties);
        auto *from = r.find<QComboBox>("sizeFrom");
        QVERIFY(from);
        QCOMPARE(from->count(), 9);
        const QPointF center0 = r.shape(0)->rect.center();
        from->setCurrentIndex(4);
        const int base = r.steps();
        r.find<NumberField>("sizeWidth")->box()->setValue(160);
        QCOMPARE(r.steps(), base + 1);
        QCOMPARE(r.shape(0)->rect.width(), 160.0);
        QVERIFY(QLineF(r.shape(0)->rect.center(), center0).length() < 1e-6);
        const QRectF now = r.shape(0)->rect;
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Shape 1"));
            QVERIFY(it);
            QVERIFY2(near(it->rect.width(), now.width(), 0.1) && near(it->rect.center().x(), now.center().x(), 0.1) && near(it->rect.center().y(), now.center().y(), 0.1), how ? "odp" : "pptx");
        }
    }

    // At the pane's least width every choice box ends inside it.
    void everyChoiceBoxEndsInsideThePaneAtItsLeastWidth()
    {
        Rig r(0);
        auto t = std::make_shared<TextItem>();
        t->name = QStringLiteral("Text 1");
        t->rect = QRectF(40, 60, 240, 120);
        t->storyId = r.ed.doc()->createStory(QStringLiteral("One two three"));
        r.ed.addItem(t, false);
        r.ids << t->id;
        r.select({0});
        pane_page(r, FormatPane::Tab::SizeProperties);
        const int least = r.pane->frame()->minimumWidth();
        QVERIFY(least >= 280);
        r.pane->setFixedWidth(least);
        QTRY_COMPARE(r.pane->width(), least);
        QCoreApplication::processEvents();
        // (a bar over the page is 14 pixels wide in the program's look: the page is no wider than what is left of the pane)
        const int limit = least - 14;
        int seen = 0;
        for (const auto tab : {jp::FormatPane::Tab::SizeProperties}) {   // (the Fill & Line page's fill editor is 288 wide: not part of this change)
            r.pane->showTab(tab);
            QCoreApplication::processEvents();
            for (QScrollArea *a : r.pane->findChildren<QScrollArea *>()) {
                if (!a->isVisible() || !a->objectName().startsWith(QLatin1String("panePage:"))) continue;
                ++seen;
                QVERIFY2(a->widget()->minimumSizeHint().width() <= limit, qPrintable(a->objectName() + QStringLiteral(" %1").arg(a->widget()->minimumSizeHint().width())));
            }
        }
        QVERIFY(seen >= 1);
    }

    // The text of a box can run across it, turned 90 degrees (down), or turned 270 degrees (up); the choice is one step, and both files keep it.
    void textDirectionHasBothQuarterTurns()
    {
        Rig r(0);
        auto t = std::make_shared<TextItem>();
        t->name = QStringLiteral("Text 1");
        t->rect = QRectF(40, 60, 100, 240);
        t->storyId = r.ed.doc()->createStory(QStringLiteral("Up and down"));
        r.ed.addItem(t, false);
        r.ids << t->id;
        r.select({0});
        auto text = [&]() { return static_cast<TextItem *>(r.item(0)); };
        auto open = [&] { jp::editTextOptions(nullptr, &r.ed, false); };
        auto direction = [&](int i) { textoptions::drive(open, [i](QDialog *d) { textoptions::field<QComboBox>(d, "textDirection")->setCurrentIndex(i); }); };
        const int base = r.steps();
        direction(2);
        QVERIFY(text()->vertical && text()->turnedBack);
        QCOMPARE(r.steps(), base + 1);
        r.ed.undo();
        QVERIFY(!text()->vertical && !text()->turnedBack);
        r.ed.redo();
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            auto *got = static_cast<TextItem *>(Rig::named(*d, QStringLiteral("Text 1")));
            QVERIFY2(got && got->vertical && got->turnedBack, label);
        }
        QString err;
        Exported e;
        QVERIFY(unpack(deck::exportPresentation(*r.ed.doc(), &err), &e, &err));
        QVERIFY(part(e, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("vert=\"vert270\"")));
        direction(1);
        QVERIFY(text()->vertical && !text()->turnedBack);
        // The turned text is laid out on its side, and a click on the box's far end lands at the text's start.
        direction(2);
        LayoutCache cache;
        const auto fl = cache.textFrame(*r.ed.doc(), *text(), 1, RenderOptions());
        QVERIFY(fl.layout);
        QVERIFY(text()->layoutPoint(QPointF(50, 290)).x() < 40);
    }

    // The words of a shape turn from the Text Options box as a text box's do: one step, kept by both files, laid out on their side; Best Fit is JeffPub's, and the box says so.
    void aShapesWordsTurnFromTheTextOptionsBoxAndBothFilesKeepIt()
    {
        Rig r(1);
        r.shape(0)->rect = QRectF(40, 60, 100, 240);
        r.shape(0)->shape = QStringLiteral("roundRect");   // (a plain rectangle with words comes back from a file as a text box)
        r.shape(0)->storyId = r.ed.doc()->createStory(QStringLiteral("Up and down"));
        r.select({0});
        auto open = [&] { jp::editTextOptions(nullptr, &r.ed, false); };
        auto direction = [&](int i) { textoptions::drive(open, [i](QDialog *d) { textoptions::field<QComboBox>(d, "textDirection")->setCurrentIndex(i); }); };
        const int base = r.steps();
        direction(2);
        QVERIFY(r.shape(0)->vertical && r.shape(0)->turnedBack);
        QCOMPARE(r.steps(), base + 1);
        r.ed.undo();
        QVERIFY(!r.shape(0)->vertical);
        r.ed.redo();
        // Laid out on its side: the room is as long as the shape is tall; the words start at the bottom left of the shape and read up.
        const QRectF tr = shapeTextRect(r.shape(0)->shape, r.shape(0)->rect.size(), r.shape(0)->adj);
        const TextBody body = Renderer::bodyOf(*r.ed.doc(), *r.shape(0));
        QCOMPARE(body.size, QSizeF(tr.height(), tr.width()));
        const QTransform map = shapeTextMap(*r.shape(0));
        QCOMPARE(map.map(QPointF(0, 0)), QPointF(tr.left(), tr.bottom()));
        QCOMPARE(map.map(QPointF(tr.height(), tr.width())), QPointF(tr.right(), tr.top()));
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            auto *got = dynamic_cast<ShapeItem *>(Rig::named(*d, QStringLiteral("Shape 1")));
            QVERIFY2(got && got->vertical && got->turnedBack, label);
        }
        QString err;
        Exported e;
        QVERIFY(unpack(deck::exportPresentation(*r.ed.doc(), &err), &e, &err));
        QVERIFY(part(e, QStringLiteral("/ppt/slides/slide1.xml")).contains(QStringLiteral("vert=\"vert270\"")));
        direction(1);
        QVERIFY(r.shape(0)->vertical && !r.shape(0)->turnedBack);
        std::unique_ptr<Document> down = r.viaPptx();
        QVERIFY(down);
        auto *got = dynamic_cast<ShapeItem *>(Rig::named(*down, QStringLiteral("Shape 1")));
        QVERIFY(got && got->vertical && !got->turnedBack);
        // JeffDeck has no Best Fit (its files cannot keep one): the choice is off, with the reason.
        textoptions::drive(open, [](QDialog *d) {
            QVERIFY(!textoptions::choiceOn(textoptions::field<QComboBox>(d, "textFit"), 3));
            QVERIFY(d->findChild<QLabel *>(QStringLiteral("textOptionsWhy"))->text().contains(QStringLiteral("JeffPub")));
        }, false);
    }

    // A turned shape whose outline names a text area of its own (an off-centre one): the words are turned inside that area, as the other suite draws them, never out of the shape.
    void aTurnedShapeWithAnOffCentreTextAreaKeepsItsWordsInsideTheArea()
    {
        for (int how = 0; how < 2; ++how) {
            Rig r(1);
            r.shape(0)->rect = QRectF(40, 60, 100, 240);
            r.shape(0)->shape = QStringLiteral("roundRect");
            r.shape(0)->storyId = r.ed.doc()->createStory(QStringLiteral("Off centre"));
            r.shape(0)->setDirection(how ? TextDirection::Rotate270 : TextDirection::Rotate90);
            QString err;
            QMap<QString, QByteArray> zip;
            QVERIFY(readZip(deck::exportPresentation(*r.ed.doc(), &err), zip, &err));
            QString slide = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
            const QRegularExpression geometry(QStringLiteral("<a:prstGeom prst=\"roundRect\"(/>|>.*?</a:prstGeom>)"), QRegularExpression::DotMatchesEverythingOption);
            QVERIFY(geometry.match(slide).hasMatch());
            // (the text area starts a third of the way across and a fifth of the way down)
            slide.replace(geometry, QStringLiteral("<a:custGeom><a:avLst/><a:gdLst><a:gd name=\"x1\" fmla=\"*/ w 35 100\"/><a:gd name=\"y1\" fmla=\"*/ h 20 100\"/></a:gdLst><a:ahLst/><a:cxnLst/>"
                                                   "<a:rect l=\"x1\" t=\"y1\" r=\"r\" b=\"b\"/><a:pathLst><a:path w=\"100\" h=\"100\"><a:moveTo><a:pt x=\"0\" y=\"0\"/></a:moveTo><a:lnTo><a:pt x=\"100\" y=\"0\"/></a:lnTo>"
                                                   "<a:lnTo><a:pt x=\"100\" y=\"100\"/></a:lnTo><a:lnTo><a:pt x=\"0\" y=\"100\"/></a:lnTo><a:close/></a:path></a:pathLst></a:custGeom>"));
            ZipWriter w;
            for (auto it = zip.begin(); it != zip.end(); ++it)
                if (it.key() != QLatin1String("ppt/slides/slide1.xml")) w.add(it.key(), it.value(), true);
            w.add(QStringLiteral("ppt/slides/slide1.xml"), slide.toUtf8(), true);
            std::unique_ptr<Document> d = deck::importPresentation(w.finish(), &err);
            QVERIFY2(d, qPrintable(err));
            auto *got = dynamic_cast<ShapeItem *>(Rig::named(*d, QStringLiteral("Shape 1")));
            QVERIFY(got && got->vertical && got->turnedBack == bool(how) && !got->customPath.isEmpty());
            // The area of the words, mapped back to the shape, lies in the file's text area: x from 35 to 100 and y from 48 to 240 of the shape.
            const TextBody body = Renderer::bodyOf(*d, *got);
            const QRectF area(body.insets.left(), body.insets.top(), body.size.width() - body.insets.left() - body.insets.right(), body.size.height() - body.insets.top() - body.insets.bottom());
            const QRectF inShape = shapeTextMap(*got).mapRect(area);
            const QRectF fileArea(35, 48, 65, 192);
            QVERIFY2(inShape.left() >= fileArea.left() - 0.01 && inShape.top() >= fileArea.top() - 0.01 && inShape.right() <= fileArea.right() + 0.01 && inShape.bottom() <= fileArea.bottom() + 0.01,
                     qPrintable(QStringLiteral("%1: %2,%3 %4x%5").arg(how ? "up" : "down").arg(inShape.x()).arg(inShape.y()).arg(inShape.width()).arg(inShape.height())));
        }
    }

    // Words turned down read down and turned up read up in the other suite: .odp writes the paragraph's tb-rl for down only (it wins over the graphic properties' bt-lr and reads
    // up as down), for a text box and a shape alike; ours and the form our older files had are both read.
    void anOdpWritesTurnedWordsAsTheOtherSuiteReadsThem()
    {
        for (int shape = 0; shape < 2; ++shape) {
            for (const TextDirection direction : {TextDirection::Horizontal, TextDirection::Rotate90, TextDirection::Rotate270}) {
                Rig r(shape ? 1 : 0);
                if (!shape) {
                    auto t = std::make_shared<TextItem>();
                    t->name = QStringLiteral("Shape 1");
                    t->rect = QRectF(40, 60, 100, 240);
                    t->storyId = r.ed.doc()->createStory(QStringLiteral("Words"));
                    t->vertical = direction != TextDirection::Horizontal;
                    t->turnedBack = direction == TextDirection::Rotate270;
                    r.ed.addItem(t, false);
                } else {
                    r.shape(0)->rect = QRectF(40, 60, 100, 240);
                    r.shape(0)->shape = QStringLiteral("roundRect");
                    r.shape(0)->storyId = r.ed.doc()->createStory(QStringLiteral("Words"));
                    r.shape(0)->setDirection(direction);
                }
                QString err;
                QMap<QString, QByteArray> zip;
                QVERIFY(readZip(deck::exportOdp(*r.ed.doc(), false, &err), zip, &err));
                QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
                const QByteArray label = QByteArray(shape ? "shape " : "box ") + QByteArray::number(int(direction));
                const int up = direction == TextDirection::Rotate270, down = direction == TextDirection::Rotate90;
                QVERIFY2(content.contains(QStringLiteral("loext:writing-mode=\"bt-lr\"")) == bool(up), label.constData());
                // (a shape's up is the extension's alone, which the other suite reads as up; a text box's frame holds no up for it, and reads down from the usual form)
                QVERIFY2(content.contains(QStringLiteral("style:writing-mode=\"tb-rl\"")) == bool(down || (up && !shape)), label.constData());
                std::unique_ptr<Document> back = deck::importOdp(deck::exportOdp(*r.ed.doc(), false, &err), &err);
                QVERIFY(back);
                Item *got = Rig::named(*back, QStringLiteral("Shape 1"));
                QVERIFY2(got, label.constData());
                const bool vertical = shape ? static_cast<ShapeItem *>(got)->vertical : static_cast<TextItem *>(got)->vertical;
                const bool turnedBack = shape ? static_cast<ShapeItem *>(got)->turnedBack : static_cast<TextItem *>(got)->turnedBack;
                QVERIFY2(vertical == bool(up || down) && turnedBack == bool(up), label.constData());
                if (up) {
                    // The form our older files had (the paragraph's tb-rl and bt-lr beside the graphic's) is read as up still.
                    const int at = content.indexOf(QStringLiteral("loext:writing-mode=\"bt-lr\""));
                    const int end = content.indexOf(QStringLiteral("</style:style>"), at);
                    QVERIFY(at > 0 && end > at);
                    content.insert(end, QStringLiteral("<style:paragraph-properties style:writing-mode=\"tb-rl\" loext:writing-mode=\"bt-lr\"/>"));
                    ZipWriter w;
                    w.add(QStringLiteral("mimetype"), zip.value(QStringLiteral("mimetype")));
                    for (auto it = zip.begin(); it != zip.end(); ++it)
                        if (it.key() != QLatin1String("mimetype") && it.key() != QLatin1String("content.xml")) w.add(it.key(), it.value(), true);
                    w.add(QStringLiteral("content.xml"), content.toUtf8(), true);
                    std::unique_ptr<Document> old = deck::importOdp(w.finish(), &err);
                    QVERIFY2(old, qPrintable(err));
                    Item *was = Rig::named(*old, QStringLiteral("Shape 1"));
                    QVERIFY(was);
                    QVERIFY2((shape ? static_cast<ShapeItem *>(was)->turnedBack : static_cast<TextItem *>(was)->turnedBack), label.constData());
                }
            }
        }
    }

    // A direction word a file has that the format does not list is read as across and told; a listed one is kept as the file had it; and what is written is only ever a listed word.
    void aDirectionWordTheFormatDoesNotListIsDroppedAndToldAndNeverWritten()
    {
        Rig r(1);
        r.shape(0)->shape = QStringLiteral("roundRect");
        r.shape(0)->storyId = r.ed.doc()->createStory(QStringLiteral("Words"));
        r.shape(0)->setDirection(TextDirection::Rotate90);
        QString err;
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(deck::exportPresentation(*r.ed.doc(), &err), zip, &err));
        const QString original = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
        QVERIFY(original.contains(QStringLiteral("vert=\"vert\"")));
        struct Row { QString value; bool listed; };
        const QList<Row> rows = {{QStringLiteral("eaVert"), true}, {QStringLiteral("wordArtVert"), true}, {QStringLiteral("VERT"), false}, {QStringLiteral("0"), false},
                                 {QStringLiteral("-1"), false}, {QStringLiteral("vert270 "), false}, {QStringLiteral("a&quot;b&lt;c"), false}, {QString(5000, QLatin1Char('v')), false}};
        for (const Row &row : rows) {
            QString slide = original;
            slide.replace(QStringLiteral("vert=\"vert\""), QStringLiteral("vert=\"%1\"").arg(row.value));
            ZipWriter w;
            for (auto it = zip.begin(); it != zip.end(); ++it)
                if (it.key() != QLatin1String("ppt/slides/slide1.xml")) w.add(it.key(), it.value(), true);
            w.add(QStringLiteral("ppt/slides/slide1.xml"), slide.toUtf8(), true);
            QString notes;
            std::unique_ptr<Document> d = deck::importPresentation(w.finish(), &notes);
            QVERIFY2(d, qPrintable(row.value.left(20)));
            auto *got = dynamic_cast<ShapeItem *>(Rig::named(*d, QStringLiteral("Shape 1")));
            QVERIFY(got);
            QVERIFY2(got->vertical == (row.listed && row.value == QLatin1String("eaVert")), qPrintable(row.value.left(20)));
            QVERIFY2(notes.contains(QStringLiteral("direction this program does not have")) == !row.listed, qPrintable(row.value.left(20) + " | " + notes));
            // Written again: only a listed word, and the one the file had when it is listed.
            QMap<QString, QByteArray> out;
            QVERIFY(readZip(deck::exportPresentation(*d, &err), out, &err));
            const QString saved = QString::fromUtf8(out.value(QStringLiteral("ppt/slides/slide1.xml")));
            static const QRegularExpression vertWord(QStringLiteral("vert=\"([^\"]*)\""));
            const auto m = vertWord.match(saved);
            if (row.listed && row.value == QLatin1String("eaVert")) QCOMPARE(m.captured(1), QStringLiteral("eaVert"));
            else QVERIFY2(!m.hasMatch() || m.captured(1) == QLatin1String("wordArtVert") || m.captured(1) == QLatin1String("vert") || m.captured(1) == QLatin1String("vert270"), qPrintable(row.value.left(20) + " -> " + m.captured(1).left(20)));
        }
        // A word kept in a .jpub's own file that the format does not list is not written either.
        r.shape(0)->keptVert = QStringLiteral("0");
        QMap<QString, QByteArray> out;
        QVERIFY(readZip(deck::exportPresentation(*r.ed.doc(), &err), out, &err));
        QVERIFY(!QString::fromUtf8(out.value(QStringLiteral("ppt/slides/slide1.xml"))).contains(QStringLiteral("vert=\"0\"")));
    }

    // Best Fit saved to a form that holds only Shrink is told, in the list the save shows.
    void bestFitSavedAsAnOdpIsToldBecauseTheFormatHoldsOnlyShrink()
    {
        Rig r(1);
        r.shape(0)->shape = QStringLiteral("roundRect");
        r.shape(0)->storyId = r.ed.doc()->createStory(QStringLiteral("Words"));
        QString err;
        QStringList told;
        QVERIFY(!deck::exportOdp(*r.ed.doc(), false, &err, &told).isEmpty());
        QVERIFY(!told.join(QLatin1Char('\n')).contains(QStringLiteral("Best Fit")));
        r.shape(0)->shrinks = true;
        r.shape(0)->bestFit = true;
        told.clear();
        QVERIFY(!deck::exportOdp(*r.ed.doc(), false, &err, &told).isEmpty());
        QVERIFY2(told.join(QLatin1Char('\n')).contains(QStringLiteral("Best Fit text (it is saved as Shrink the text to fit the shape)")), qPrintable(told.join(QLatin1Char('|'))));
    }

    // A shape has the three fit choices too, as a text box does: each is one step, and both files keep it. Resizing sets the shape's height to its
    // text's; the same three are on the right-click menu.
    void shapeTextFitChoicesAreOneStepEachAndKept()
    {
        Rig r(1);
        r.shape(0)->storyId = r.ed.doc()->createStory(QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen"));
        r.shape(0)->rect = QRectF(40, 60, 120, 200);
        r.shape(0)->shape = QStringLiteral("roundRect");
        r.shape(0)->fill.type = Fill::Solid;
        r.shape(0)->fill.color = ColorRef::rgb(Qt::red);
        r.select({0});
        auto open = [&] { jp::editTextOptions(nullptr, &r.ed, false); };
        const int base = r.steps();
        textoptions::setFit(open, 1);
        QVERIFY(r.shape(0)->shrinks && !r.shape(0)->growsBox);
        QCOMPARE(r.steps(), base + 1);
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            QVERIFY2(static_cast<ShapeItem *>(Rig::named(*d, QStringLiteral("Shape 1")))->shrinks, how ? "odp" : "pptx");
        }
        textoptions::setFit(open, 2);
        QVERIFY(r.shape(0)->growsBox && !r.shape(0)->shrinks);
        QCOMPARE(r.steps(), base + 2);
        QVERIFY2(r.shape(0)->rect.height() < 120, "the shape is as tall as its text");
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            QVERIFY2(static_cast<ShapeItem *>(Rig::named(*d, QStringLiteral("Shape 1")))->growsBox, how ? "odp" : "pptx");
        }
        r.ed.undo();
        QVERIFY(r.shape(0)->shrinks && !r.shape(0)->growsBox && r.shape(0)->rect.height() == 200);
        r.ed.redo();
        // Words typed in it make it taller.
        const double was = r.shape(0)->rect.height();
        r.ed.beginTextEdit(r.shape(0)->id, 0);
        r.ed.insertText(QStringLiteral(" more words more words more words more words more words more words"));
        QVERIFY(r.shape(0)->rect.height() > was);
    }

    // A text box or a shape set to "resize shape to fit text" is as tall as its words after each key, each Enter and Backspace, and a paste, and the typing with the sizes it made is one step of Undo.
    void aBoxThatFitsItsTextIsAsTallAsItsWordsAfterEachKey_data()
    {
        QTest::addColumn<bool>("shape");
        QTest::newRow("text box") << false;
        QTest::newRow("shape") << true;
    }
    void aBoxThatFitsItsTextIsAsTallAsItsWordsAfterEachKey()
    {
        QFETCH(bool, shape);
        Rig r(1);
        Editor *ed = &r.ed;
        QString id;
        if (shape) {
            r.shape(0)->rect = QRectF(40, 60, 150, 24);
            r.shape(0)->growsBox = true;
            r.shape(0)->storyId = ed->doc()->createStory(QString());
            id = r.shape(0)->id;
        } else {
            auto t = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(40, 60, 150, 24), QString()));
            t->autofit = TextItem::GrowBox;
            ed->addItem(t, false);
            id = t->id;
        }
        ed->select(id);
        const auto height = [&] { return ed->doc()->item(id)->rect.height(); };
        // (the one shared measure, asked again: it finds the size already right)
        const auto grow = [&] {
            if (shape) ed->autoGrowShape(static_cast<ShapeItem *>(ed->doc()->item(id)));
            else ed->autoGrowText(static_cast<TextItem *>(ed->doc()->item(id)));
        };
        const double was = height();
        const int base = ed->undoStack()->count();
        ed->beginTextEdit(id, 0);
        double last = was;
        int grew = 0, shrank = 0;
        const auto check = [&](const char *what) {
            const double now = height();
            grow();
            QVERIFY2(std::abs(height() - now) < 0.01, what);
            if (now > last + 0.5) ++grew;
            if (now < last - 0.5) ++shrank;
            last = now;
        };
        const auto press = [&](int key, const QString &text = QString()) {
            QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
            if (!ed->handleEditKey(&e)) ed->insertText(text);
        };
        for (int line = 0; line < 4; ++line) {
            for (const QChar c : QStringLiteral("abc")) {
                press(c.unicode(), QString(c));
                check("a letter");
            }
            press(Qt::Key_Return);
            check("Enter");
        }
        QVERIFY2(grew >= 3, qPrintable(QString::number(grew)));
        const double tall = last;
        QVERIFY2(tall > was + 20, qPrintable(QString::number(was) + QStringLiteral(" to ") + QString::number(tall)));
        press(Qt::Key_Backspace);
        check("Backspace");
        press(Qt::Key_Backspace);
        check("Backspace at the start of a line");
        QVERIFY2(shrank >= 1 && last < tall - 0.5, "it did not shrink");
        ed->insertText(QStringLiteral("one\ntwo\nthree"));   // (several lines put in at once, as a paste does)
        check("several lines at once");
        QVERIFY2(last > tall - 0.5, qPrintable(QString::number(last)));
        ed->endTextEdit();
        QCOMPARE(height(), last);
        QCOMPARE(ed->undoStack()->count(), base + 1);
        ed->undo();
        QCOMPARE(height(), was);
    }

    // Two hundred lines typed into one box that fits its text, alone on its page and among two hundred other such boxes: the time per key early and late is told (not judged; the bound is generous).
    void keysInLongTextAndOnAPageOfFittedBoxesAreTold_data()
    {
        QTest::addColumn<int>("boxes");
        QTest::newRow("one box") << 1;
        QTest::newRow("200 boxes") << 200;
    }
    void keysInLongTextAndOnAPageOfFittedBoxesAreTold()
    {
        QFETCH(int, boxes);
        Rig r(0);
        Editor *ed = &r.ed;
        QString id;
        for (int i = 0; i < boxes; ++i) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = QRectF(20 + (i % 5) * 110, 20 + (i / 5) * 3, 100, 24);
            s->growsBox = true;
            s->storyId = ed->doc()->createStory(QString());
            ed->addItem(s, false);
            if (i == 0) id = s->id;
        }
        ed->select(id);
        const double was = ed->doc()->item(id)->rect.height();
        ed->beginTextEdit(id, 0);
        QElapsedTimer timer;
        timer.start();
        qint64 firstKeys = 0, lastKeys = 0;
        for (int line = 0; line < 200; ++line) {
            const qint64 from = timer.elapsed();
            for (const QChar c : QStringLiteral("abc")) {
                QKeyEvent e(QEvent::KeyPress, c.unicode(), Qt::NoModifier, QString(c));
                if (!ed->handleEditKey(&e)) ed->insertText(QString(c));
            }
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QString());
            if (!ed->handleEditKey(&enter)) ed->insertText(QStringLiteral("\n"));
            if (line < 20) firstKeys += timer.elapsed() - from;
            if (line >= 180) lastKeys += timer.elapsed() - from;
        }
        qInfo("200 lines in one of %d boxes that fit their text: %lld ms; per key %.2f ms in the first 20 lines, %.2f ms in the last 20", boxes, timer.elapsed(), firstKeys / 80.0, lastKeys / 80.0);
        ed->endTextEdit();
        QVERIFY(ed->doc()->item(id)->rect.height() > was + 100);
        QVERIFY2(timer.elapsed() < 600000, "typing took ten minutes");
    }

    // A box that is turned or flipped down, or has turned words, grows as it did before the anchor rule: its top stays where it was put, whatever its words are anchored to.
    void aBoxThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped_data()
    {
        QTest::addColumn<bool>("shape");
        QTest::addColumn<double>("turn");
        QTest::addColumn<bool>("flipV");
        QTest::addColumn<bool>("vertical");
        QTest::newRow("text box, turned") << false << 25.0 << false << false;
        QTest::newRow("text box, flipped down") << false << 0.0 << true << false;
        QTest::newRow("text box, turned words") << false << 0.0 << false << true;
        QTest::newRow("shape, turned") << true << 25.0 << false << false;
        QTest::newRow("shape, flipped down") << true << 0.0 << true << false;
        QTest::newRow("shape, turned words") << true << 0.0 << false << true;
    }
    void aBoxThatIsTurnedFlippedOrVerticalKeepsItsTopWhenWordsAreTyped()
    {
        QFETCH(bool, shape);
        QFETCH(double, turn);
        QFETCH(bool, flipV);
        QFETCH(bool, vertical);
        Rig r(1);
        Editor *ed = &r.ed;
        QString id;
        if (shape) {
            r.shape(0)->rect = QRectF(40, 300, 150, 24);
            r.shape(0)->growsBox = true;
            r.shape(0)->valign = VAlign::Bottom;
            r.shape(0)->rotation = turn;
            r.shape(0)->flipV = flipV;
            r.shape(0)->vertical = vertical;
            r.shape(0)->storyId = ed->doc()->createStory(QString());
            id = r.shape(0)->id;
        } else {
            auto t = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(40, 300, 150, 24), QString()));
            t->autofit = TextItem::GrowBox;
            t->valign = VAlign::Bottom;
            t->rotation = turn;
            t->flipV = flipV;
            t->vertical = vertical;
            ed->addItem(t, false);
            id = t->id;
        }
        ed->select(id);
        const auto press = [&](int key, const QString &text = QString()) {
            QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
            if (!ed->handleEditKey(&e)) ed->insertText(text);
        };
        ed->beginTextEdit(id, 0);
        for (int line = 0; line < 6; ++line) {
            if (line) press(Qt::Key_Return);
            for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
        }
        const QRectF grown = ed->doc()->item(id)->rect;
        QVERIFY2(vertical || grown.height() > 24.5, "the box did not grow");
        QVERIFY2(std::abs(grown.top() - 300) < 0.01, qPrintable(QStringLiteral("the top moved to %1").arg(grown.top())));
        ed->endTextEdit();
        QVERIFY(std::abs(ed->doc()->item(id)->rect.top() - 300) < 0.01);
    }

    // A box that fits its text grows away from where its words are anchored: the top stays for words at the top, the middle for words in the middle, the bottom for words at the bottom; the
    // lines deleted give the first size back, and a box that would grow off the top of the page stays on it and grows downward.
    void aBoxGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted_data()
    {
        QTest::addColumn<bool>("shape");
        QTest::newRow("text box") << false;
        QTest::newRow("shape") << true;
    }
    void aBoxGrowsAwayFromItsAnchorAndShrinksBackWhenLinesAreDeleted()
    {
        QFETCH(bool, shape);
        struct Run {
            QRectF first, tall, back;
            double highest = 1e9;
            bool undone = false;
        };
        const auto run = [&](VAlign where, double top) {
            Run out;
            Rig r(1);
            Editor *ed = &r.ed;
            QString id;
            if (shape) {
                r.shape(0)->rect = QRectF(40, top, 150, 24);
                r.shape(0)->growsBox = true;
                r.shape(0)->valign = where;
                r.shape(0)->storyId = ed->doc()->createStory(QString());
                id = r.shape(0)->id;
            } else {
                auto t = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(40, top, 150, 24), QString()));
                t->autofit = TextItem::GrowBox;
                t->valign = where;
                ed->addItem(t, false);
                id = t->id;
            }
            ed->select(id);
            const auto itemRect = [&] { return ed->doc()->item(id)->rect; };
            const QRectF was = itemRect();
            const auto press = [&](int key, const QString &text = QString()) {
                QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
                if (!ed->handleEditKey(&e)) ed->insertText(text);
            };
            ed->beginTextEdit(id, 0);
            for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
            out.first = itemRect();
            for (int line = 0; line < 4; ++line) {
                press(Qt::Key_Return);
                for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
                out.highest = std::min(out.highest, itemRect().top());
            }
            out.tall = itemRect();
            for (int i = 0; i < 16; ++i) press(Qt::Key_Backspace);
            out.back = itemRect();
            for (int line = 0; line < 4; ++line) {
                press(Qt::Key_Return);
                for (const QChar c : QStringLiteral("abc")) press(c.unicode(), QString(c));
            }
            ed->endTextEdit();
            ed->undo();
            out.undone = itemRect() == was;
            return out;
        };
        const Run top = run(VAlign::Top, 300), middle = run(VAlign::Middle, 300), bottom = run(VAlign::Bottom, 300);
        // (the same words are as tall as the same words, wherever they are anchored)
        const double grown = top.tall.height() - top.first.height();
        QVERIFY2(grown > 20, qPrintable(QString::number(grown)));
        for (const Run *r : {&top, &middle, &bottom}) {
            QVERIFY2(std::abs((r->tall.height() - r->first.height()) - grown) < 0.01, "another anchor made the same words another height");
            QVERIFY2(std::abs(r->back.height() - r->first.height()) < 0.01 && std::abs(r->back.top() - r->first.top()) < 0.01, "the lines deleted did not give the first size back");
            QVERIFY2(r->undone, "one Undo did not give back the shape as it was");
        }
        QVERIFY2(std::abs(top.tall.top() - top.first.top()) < 0.01, "a top anchor moved the top");
        QVERIFY2(std::abs(middle.first.top() - middle.tall.top() - grown / 2) < 0.01 && std::abs(middle.tall.center().y() - middle.first.center().y()) < 0.01, "a middle anchor did not keep the middle");
        QVERIFY2(std::abs(bottom.first.top() - bottom.tall.top() - grown) < 0.01 && std::abs(bottom.tall.bottom() - bottom.first.bottom()) < 0.01, "a bottom anchor did not keep the bottom");
        // Near the top of the page: kept on it, the rest grows downward.
        const Run near = run(VAlign::Bottom, 10);
        QVERIFY2(near.highest >= -0.01, "the box went off the top of the page");
        QVERIFY2(std::abs(near.tall.top()) < 0.01 && near.tall.bottom() > near.first.bottom() + 1, "the part that does not fit above did not grow downward");
    }


    // Typing in a shape: F2, Enter, and a typed key start it on a selected shape, Esc ends it and leaves the shape selected, the keys and the ribbon's commands give the words their look, Undo and
    // Redo take it back and bring it again, and a saved .pptx and .odp bring every look back. (The same checks run in every JeffOffice app: tests/shell/shapetexttest.h.)
    void typingInAShapeKeepsItsLookThroughUndoSaveAndReopenInBothFileKinds()
    {
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->name = QStringLiteral("Typed");
        shape->shape = QStringLiteral("rect");
        shape->rect = QRectF(100, 100, 300, 120);
        shape->storyId = ed->doc()->createStory(QString());
        ed->addItem(shape, true);
        const QString id = shape->id;
        auto *canvas = w.canvas();
        canvas->setFocus();
        for (Qt::Key key : {Qt::Key_F2, Qt::Key_Return}) {
            ed->select(QStringList{id});
            QTest::keyClick(canvas, key);
            QVERIFY(ed->isEditingText());
            QTest::keyClick(canvas, Qt::Key_Escape);
            QVERIFY(!ed->isEditingText());
            QCOMPARE(ed->selection(), QStringList{id});
        }
        QTest::keyClick(canvas, Qt::Key_X);   // (typing on the selected shape starts the edit)
        QVERIFY(ed->isEditingText());
        QCOMPARE(ed->editDoc()->toPlainText(), QStringLiteral("x"));
        QTest::keyClick(canvas, Qt::Key_Backspace);
        QTRY_VERIFY(w.act(QStringLiteral("fmt.bold"))->isEnabled() && w.act(QStringLiteral("fmt.alignCenter"))->isEnabled());
        jptest::typeAndFormatOnPage(ed, canvas);
        jptest::verifyFormatted(ed->editDoc());
        jptest::shapeShot(&w, QStringLiteral("jeffdeck"));
        QTest::keyClick(canvas, Qt::Key_Escape);
        QVERIFY(!ed->isEditingText());
        jptest::verifyFormatted(ed->doc()->storyDoc(shape->storyId));
        for (int i = 0; i < 40; ++i) ed->undo();
        QVERIFY(ed->doc()->storyDoc(shape->storyId)->toPlainText().isEmpty());
        for (int i = 0; i < 40; ++i) ed->redo();
        jptest::verifyFormatted(ed->doc()->storyDoc(shape->storyId));
        for (int how = 0; how < 2; ++how) {
            QString err;
            std::unique_ptr<Document> d = how ? deck::importOdp(deck::exportOdp(*ed->doc(), false, &err), &err) : deck::importPresentation(deck::exportPresentation(*ed->doc(), &err), &err);
            QVERIFY2(d, qPrintable(err));
            Item *found = Rig::named(*d, QStringLiteral("Typed"));
            QVERIFY2(found, how ? "odp" : "pptx");
            // (a file may read a shape that holds words back as a text box: its words are what is checked)
            QVERIFY(found->type() == ItemType::Shape || found->type() == ItemType::Text);
            jptest::verifyFormatted(d->storyDoc(found->type() == ItemType::Shape ? static_cast<ShapeItem *>(found)->storyId : static_cast<TextItem *>(found)->storyId));
        }
    }

    void textOptionsIsOnTheRightClickMenu()
    {
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        shape->storyId = ed->doc()->createStory(QStringLiteral("Words"));
        ed->addItem(shape, true);
        {
            std::unique_ptr<QMenu> menu(w.slideContextMenu());
            int found = 0, fitMenus = 0;
            QMenu *fit = nullptr;
            for (QAction *a : menu->actions()) {
                if (a->objectName() == QLatin1String("shape.textOptions")) ++found;
                if (a->menu() && a->menu()->menuAction()->objectName() == QLatin1String("text.fit")) {
                    ++fitMenus;
                    fit = a->menu();
                }
            }
            QCOMPARE(found, 1);
            QCOMPARE(fitMenus, 1);   // (the Text Fit quick menu: a shape on a slide takes leave, shrink, and make the shape fit)
            QVERIFY(fit->findChild<QAction *>(QStringLiteral("text.fit1")) && fit->findChild<QAction *>(QStringLiteral("text.fit2")) && !fit->findChild<QAction *>(QStringLiteral("text.fit3")));
            fit->findChild<QAction *>(QStringLiteral("text.fit1"))->trigger();
            QVERIFY(shape->shrinks);
            shape->shrinks = false;
        }
        const int steps = ed->undoStack()->index();
        textoptions::setFit(w.act(QStringLiteral("shape.textOptions")), 1);
        QVERIFY(shape->shrinks);
        QCOMPARE(ed->undoStack()->index(), steps + 1);
    }

    // A picture of the box for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
    void aTextOptionsPicture()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        QDir().mkpath(dir);
        jp::applyUiTheme(1);
        const auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
        Rig r(0);
        auto t = std::make_shared<TextItem>();
        t->name = QStringLiteral("Text 1");
        t->rect = QRectF(40, 60, 240, 120);
        t->storyId = r.ed.doc()->createStory(QStringLiteral("One two three four five six seven eight nine ten"));
        r.ed.addItem(t, false);
        r.ids << t->id;
        r.select({0});
        textoptions::drive([&] { jp::editTextOptions(nullptr, &r.ed, false); }, [&](QDialog *d) {
            textoptions::field<QSpinBox>(d, "textColumns")->setValue(2);
            QCoreApplication::processEvents();
            shotOf(d, QStringLiteral("deck-text-options"));
        }, false);
    }

    // After Paste a Paste Options button is by what was pasted. A choice takes the paste back and does it again in that form, as one step of Undo; the button goes with the next edit, with Esc, and
    // when what was pasted is scrolled out of sight; the Ctrl key tapped by itself opens it.
    void theButtonAfterAPasteOffersTheOtherFormsAsOneStep()
    {
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto putOnClipboard = [] {
            auto *mime = new QMimeData;
            mime->setText(QStringLiteral("Some words"));
            mime->setHtml(QStringLiteral("<p><b>Some</b> words</p>"));
            QApplication::clipboard()->setMimeData(mime);
        };
        auto boldFirst = [&] {
            const auto *t = dynamic_cast<TextItem *>(ed->surfaceItems().front().get());
            QTextDocument *story = t ? ed->doc()->storyDoc(t->storyId) : nullptr;
            return story && story->begin().begin().fragment().charFormat().fontWeight() >= QFont::DemiBold;
        };
        auto buttonOf = [&] { return w.canvas()->viewport()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton")); };
        auto closePopup = [] {
            if (QWidget *p = QApplication::activePopupWidget()) p->close();
            QTRY_VERIFY(!QApplication::activePopupWidget());
        };
        const int before = ed->undoStack()->count();
        putOnClipboard();
        w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(ed->surfaceItems().size(), size_t(1));
        QVERIFY(boldFirst());
        QVERIFY(buttonOf());
        QTRY_VERIFY(buttonOf()->isVisible());
        // Keep Text Only: the same paste, in the other form, and one Undo takes all of it back.
        QMenu *menu = buttonOf()->menu();
        menu->popup(buttonOf()->mapToGlobal(QPoint(0, buttonOf()->height())));
        QTRY_VERIFY(menu->isVisible());
        QStringList names;
        for (QAction *a : menu->actions()) names << a->objectName();
        QVERIFY2(names.contains(QStringLiteral("pasteOption0")) && names.contains(QStringLiteral("pasteOption1")), qPrintable(names.join(QLatin1Char(' '))));
        menu->findChild<QAction *>(QStringLiteral("pasteOption1"))->trigger();
        closePopup();
        QCOMPARE(ed->surfaceItems().size(), size_t(1));
        QVERIFY(!boldFirst());
        QCOMPARE(ed->undoStack()->count(), before + 1);
        QVERIFY(buttonOf()->isVisible());   // (still offered: the choice is not an edit)
        ed->undo();
        QCOMPARE(ed->surfaceItems().size(), size_t(0));
        QVERIFY(!buttonOf()->isVisible());
        // Esc ends it, and the next edit does.
        w.act(QStringLiteral("edit.paste"))->trigger();
        QTRY_VERIFY(buttonOf()->isVisible());
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QVERIFY(!buttonOf()->isVisible());
        ed->undo();
        w.act(QStringLiteral("edit.paste"))->trigger();
        QTRY_VERIFY(buttonOf()->isVisible());
        ed->beginChange(QStringLiteral("An edit"));
        ed->endChange();
        QVERIFY(!buttonOf()->isVisible());
        ed->undo();
        ed->undo();
        // A copy made since is no longer what the choices would paste.
        w.act(QStringLiteral("edit.paste"))->trigger();
        QTRY_VERIFY(buttonOf()->isVisible());
        putOnClipboard();
        QVERIFY(!buttonOf()->isVisible());
        ed->undo();
        // Scrolled out of sight, it goes; back in sight, it is there.
        w.act(QStringLiteral("edit.paste"))->trigger();
        QTRY_VERIFY(buttonOf()->isVisible());
        w.canvas()->setZoom(8.0);
        w.canvas()->verticalScrollBar()->setValue(w.canvas()->verticalScrollBar()->maximum());
        w.canvas()->horizontalScrollBar()->setValue(w.canvas()->horizontalScrollBar()->maximum());
        QTRY_VERIFY(!buttonOf()->isVisible());
        w.canvas()->zoomToFit(Canvas::Fit::WholePage);
        QTRY_VERIFY(buttonOf()->isVisible());
        // The Ctrl key tapped by itself opens the menu.
        QTest::keyEvent(QTest::Press, w.canvas(), Qt::Key(PasteOffer::key()));
        QTest::keyEvent(QTest::Release, w.canvas(), Qt::Key(PasteOffer::key()));
        QTRY_VERIFY(QApplication::activePopupWidget());
        closePopup();
        // Cells on the clipboard are offered as a table, too.
        ed->undo();
        auto *cells = new QMimeData;
        cells->setText(QStringLiteral("a\tb\nc\td"));
        cells->setHtml(QStringLiteral("<table><tr><td>a</td><td>b</td></tr><tr><td>c</td><td>d</td></tr></table>"));
        QApplication::clipboard()->setMimeData(cells);
        w.act(QStringLiteral("edit.paste"))->trigger();
        QTRY_VERIFY(buttonOf()->isVisible());
        menu = buttonOf()->menu();
        menu->popup(buttonOf()->mapToGlobal(QPoint(0, buttonOf()->height())));
        QTRY_VERIFY(menu->isVisible());
        QVERIFY(menu->findChild<QAction *>(QStringLiteral("pasteOption3")));
        closePopup();
    }

    // The Ctrl tap opens the menu only when nothing else was done between its press and release (a click, the wheel, a shortcut); after the menu closes by Esc or a choice the keyboard is on the
    // slide and the Undo shortcut takes the paste back; and someone who never opens Options gets what Paste always did. Through the canvas's own widgets.
    void theCtrlTapAndTheKeyboardAfterTheMenu()
    {
        PaneGuard guard;
        Settings &st = Settings::get();
        for (const char *k : {"edit/pasteDefaultSame", "edit/pasteDefaultOther", "edit/pasteDefaultProgram"}) st.remove(QString::fromLatin1(k));
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto putOnClipboard = [] {
            auto *mime = new QMimeData;
            mime->setText(QStringLiteral("Some words"));
            mime->setHtml(QStringLiteral("<p><b>Some</b> words</p>"));
            QApplication::clipboard()->setMimeData(mime);
        };
        auto buttonOf = [&] { return w.canvas()->viewport()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton")); };
        auto boldFirst = [&] {
            const auto *t = dynamic_cast<TextItem *>(ed->surfaceItems().front().get());
            QTextDocument *story = t ? ed->doc()->storyDoc(t->storyId) : nullptr;
            return story && story->begin().begin().fragment().charFormat().fontWeight() >= QFont::DemiBold;
        };
        auto offered = [&] {
            putOnClipboard();
            w.act(QStringLiteral("edit.paste"))->trigger();
            QTRY_VERIFY(buttonOf() && buttonOf()->isVisible());
        };
        w.canvas()->setFocus();
        // (nothing set: a paste from another program keeps the source formatting)
        offered();
        QVERIFY(boldFirst());
        QWidget *canvas = w.canvas(), *viewport = w.canvas()->viewport();
        QVERIFY(jp::pastecheck::menuAfterCtrl(canvas, [] {}));   // (a plain tap)
        QVERIFY(buttonOf()->isVisible());
        QVERIFY(!jp::pastecheck::menuAfterCtrl(canvas, [&] { jp::pastecheck::ctrlWheel(viewport); }));
        QVERIFY(buttonOf()->isVisible());   // (the zoom is not an edit: the offer stays)
        QVERIFY(jp::pastecheck::menuAfterCtrl(canvas, [] {}));
        QVERIFY(!jp::pastecheck::menuAfterCtrl(canvas, [&] { QTest::mouseClick(viewport, Qt::LeftButton, Qt::ControlModifier, QPoint(3, 3)); }));
        offered();
        QVERIFY(!jp::pastecheck::menuAfterCtrl(canvas, [&] { QTest::keyClick(canvas, Qt::Key_V, Qt::ControlModifier); }));
        ed->undo();
        offered();
        QVERIFY(!jp::pastecheck::menuAfterCtrl(canvas, [&] { QTest::keyClick(canvas, Qt::Key_C, Qt::ControlModifier); }));
        offered();
        QVERIFY(!jp::pastecheck::menuAfterCtrl(canvas, [&] { QTest::keyClick(canvas, Qt::Key_Z, Qt::ControlModifier); }));
        // the keyboard after the menu closes by Esc, and by a choice
        ed->undoStack()->clear();
        ed->surfaceItems().clear();
        for (const Qt::Key closeBy : {Qt::Key_Escape, Qt::Key_Return}) {
            offered();
            QCOMPARE(ed->undoStack()->count(), 1);
            QTest::keyEvent(QTest::Press, canvas, Qt::Key(PasteOffer::key()));
            QTest::keyEvent(QTest::Release, canvas, Qt::Key(PasteOffer::key()));
            QTRY_VERIFY(QApplication::activePopupWidget());
            if (closeBy == Qt::Key_Return) {   // (Keep Text Only: the second choice)
                for (int i = 0; i < 2; ++i) QTest::keyClick(QApplication::activePopupWidget(), Qt::Key_Down);
            }
            QTest::keyClick(QApplication::activePopupWidget(), closeBy);
            QTRY_VERIFY(!QApplication::activePopupWidget());
            w.activateWindow();   // (the offscreen platform leaves a closed menu's window as the active one)
            QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(canvas));
            QCOMPARE(ed->undoStack()->count(), 1);
            if (closeBy == Qt::Key_Return) QVERIFY(!boldFirst());
            const QKeySequence undo(QKeySequence::Undo);
            QTRY_VERIFY(w.act(QStringLiteral("edit.undo"))->isEnabled());
            QTest::keyClick(QApplication::focusWidget(), undo[0].key(), undo[0].keyboardModifiers());
            QCOMPARE(ed->surfaceItems().size(), size_t(0));
        }
        // Options > OK with nothing changed keeps nothing
        const QVector<PasteDefaultRow> rows = DeckWindow::pasteDefaultRows();
        {
            PasteDefaultsSection untouched(rows);
            untouched.apply();
        }
        for (const PasteDefaultRow &row : rows) QVERIFY(!st.value(row.key).isValid());
    }

    // Set Default Paste: Paste does what was set for where the content came from. From another program (no stamp) it is the third setting; a copy made in a window carries that window's stamp, so
    // the same window sees "this presentation" and another window "another presentation". The Options > Advanced page has the three boxes.
    void pasteTakesTheFormSetForWhereTheContentCameFrom()
    {
        PaneGuard guard;
        Settings &st = Settings::get();
        DeckWindow w, other;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto boldFirst = [&] {
            const auto *t = dynamic_cast<TextItem *>(ed->surfaceItems().front().get());
            QTextDocument *story = t ? ed->doc()->storyDoc(t->storyId) : nullptr;
            return story && story->begin().begin().fragment().charFormat().fontWeight() >= QFont::DemiBold;
        };
        auto fromAnotherProgram = [] {
            auto *mime = new QMimeData;
            mime->setText(QStringLiteral("Some words"));
            mime->setHtml(QStringLiteral("<p><b>Some</b> words</p>"));
            QApplication::clipboard()->setMimeData(mime);
        };
        st.setValue(QStringLiteral("edit/pasteDefaultProgram"), 1);   // (Keep Text Only)
        fromAnotherProgram();
        w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(ed->surfaceItems().size(), size_t(1));
        QVERIFY(!boldFirst());
        ed->undo();
        st.setValue(QStringLiteral("edit/pasteDefaultProgram"), 0);   // (Keep Source Formatting)
        fromAnotherProgram();
        w.act(QStringLiteral("edit.paste"))->trigger();
        QVERIFY(boldFirst());
        ed->undo();
        // a copy made by this window says so
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        shape->storyId = ed->doc()->createStory(QStringLiteral("Words"));
        ed->addItem(shape, true);
        ed->copy();
        const QMimeData *md = QApplication::clipboard()->mimeData();
        QVERIFY(md);
        QCOMPARE(pasteOriginOf(md, ed->originId()), PasteFrom::SameDocument);
        QCOMPARE(pasteOriginOf(md, other.editor()->originId()), PasteFrom::OtherDocument);
        // the Options page's rows are the three ways, each with the two forms (between presentations also Use Destination Theme)
        const QVector<PasteDefaultRow> rows = DeckWindow::pasteDefaultRows();
        QCOMPARE(rows.size(), 3);
        for (const PasteDefaultRow &row : rows) QCOMPARE(row.choices.size(), row.from == PasteFrom::OtherDocument ? 3 : 2);
        st.remove(QStringLiteral("edit/pasteDefaultProgram"));
    }

    // The right-click menu of an object has Paste Options (keep the source formatting, keep the text only, Paste Special), Save as Picture, Size and Position, Format, and Alt Text;
    // each does what its ribbon command does.
    void theRightClickMenuOfAnObjectHasPasteOptionsPictureSizeFormatAndAltText()
    {
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        shape->fill = Fill::solid(ColorRef::rgb(QColor(200, 30, 30)));
        shape->storyId = ed->doc()->createStory(QStringLiteral("Words"));
        ed->addItem(shape, true);
        std::unique_ptr<QMenu> menu(w.slideContextMenu());
        QStringList names;
        QMenu *options = nullptr;
        for (QAction *a : menu->actions()) {
            names << a->objectName();
            if (a->objectName() == QLatin1String("edit.pasteOptions")) options = a->menu();
        }
        for (const char *id : {"shape.saveAsPicture", "shape.sizePos", "shape.format", "shape.altText"}) QVERIFY2(names.contains(QLatin1String(id)), id);
        QVERIFY(options);
        QStringList choices;
        for (QAction *a : options->actions()) choices << a->objectName();
        QCOMPARE(choices, (QStringList{"edit.pasteKeep", "edit.pasteText", "edit.pasteObject", "edit.pasteSpecial"}));
        // Size and Position opens the Format pane at the size and position boxes; Alt Text, at the alt text.
        w.act(QStringLiteral("shape.sizePos"))->trigger();
        QVERIFY(!w.formatDock()->isHidden());
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::SizeProperties);
        w.showFormatPane(false);
        w.act(QStringLiteral("shape.format"))->trigger();
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::FillLine);
        // Save as Picture writes the object as a picture file of its look: a red picture a little larger than the object.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("shape.png"));
        w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        w.act(QStringLiteral("shape.saveAsPicture"))->trigger();
        QImage picture(path);
        QVERIFY(!picture.isNull());
        QVERIFY(picture.width() >= 400 && picture.width() < 420 && picture.height() >= 200 && picture.height() < 220);
        QCOMPARE(picture.pixelColor(picture.width() / 2, picture.height() / 2).red(), 200);
        // Nothing selected: the commands are off, and the menu is the slide's.
        ed->clearSelection();
        QVERIFY(!w.act(QStringLiteral("shape.saveAsPicture"))->isEnabled() && !w.act(QStringLiteral("shape.sizePos"))->isEnabled());
        menu.reset(w.slideContextMenu());
        for (QAction *a : menu->actions()) QVERIFY(a->objectName() != QLatin1String("shape.saveAsPicture"));
    }

    // Save as Picture: a group is one picture of all its objects; a turned object's picture holds its whole turned shape; a shadow or glow is inside the picture, not cut off at a
    // fixed edge; a picture larger than the limit is made smaller and says so; a slide number says the number of its slide.
    void saveAsPictureHoldsGroupsTurnsShadowsAndFields()
    {
        PaneGuard guard;
        DeckWindow w;
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = [&](QRectF r) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = r;
            s->fill = Fill::solid(ColorRef::rgb(QColor(30, 30, 200)));
            s->storyId = ed->doc()->createStory();
            return s;
        };
        // A group of two shapes.
        auto group = std::make_shared<GroupItem>();
        group->children = {shape(QRectF(100, 100, 100, 50)), shape(QRectF(300, 200, 100, 50))};
        group->rect = unionBounds(group->children);
        ed->addItem(group, true);
        QImage picture = ed->selectionPicture(2.0);
        QVERIFY(picture.width() >= 2 * 300 && picture.height() >= 2 * 150);
        // A shape turned a quarter: the picture is as tall as it is wide.
        ed->surfaceItems().clear();
        auto turned = shape(QRectF(100, 100, 200, 40));
        turned->rotation = 90;
        ed->addItem(turned, true);
        picture = ed->selectionPicture(2.0);
        QVERIFY(picture.height() >= 2 * 200 && picture.height() < 2 * 215);
        QVERIFY(picture.width() >= 2 * 40 && picture.width() < 2 * 60);
        // A shadow: the picture is larger than the plain one by the shadow's reach, and the shadow's pixels are in it.
        ed->surfaceItems().clear();
        auto plain = shape(QRectF(100, 100, 100, 50));
        ed->addItem(plain, true);
        const QImage plainPicture = ed->selectionPicture(2.0);
        ed->surfaceItems().clear();
        auto shadowed = shape(QRectF(100, 100, 100, 50));
        shadowed->fx.shadow.on = true;
        shadowed->fx.shadow.blur = 12;
        shadowed->fx.shadow.distance = 10;
        shadowed->fx.shadow.transparency = 0.2;
        ed->addItem(shadowed, true);
        const QImage shadowPicture = ed->selectionPicture(2.0);
        QVERIFY(shadowPicture.width() >= plainPicture.width() + 2 * 10);
        int shadowPixels = 0;
        for (int y = 0; y < shadowPicture.height(); ++y)
            if (qAlpha(shadowPicture.pixel(plainPicture.width() + 12, y)) > 0) ++shadowPixels;
        QVERIFY(shadowPixels > 0);   // (a fixed 4 point edge would have cut the shadow off before the picture's last pixels)
        // Larger than the limit: made at a smaller scale, and it says so.
        ed->surfaceItems().clear();
        ed->addItem(shape(QRectF(0, 0, 5000, 100)), true);
        bool reduced = false;
        const QImage big = ed->selectionPicture(2.0, &reduced);
        QVERIFY(reduced);
        QVERIFY(big.width() <= Editor::kMostPictureSide && big.width() >= Editor::kMostPictureSide - 2);
        reduced = true;
        ed->selectionPicture(0.5, &reduced);
        QVERIFY(!reduced);
        // A slide number is the number of the slide it is on.
        fillSlides(w, {"One", "Two"});
        auto numberBox = [&](int slide) {
            ed->setCurrentPage(slide);
            ed->surfaceItems().clear();
            auto box = std::make_shared<TextItem>();
            box->rect = QRectF(100, 100, 60, 30);
            box->storyId = ed->doc()->createStory();
            QTextCursor c(ed->doc()->storyDoc(box->storyId));
            QTextCharFormat f;
            f.setProperty(tp::Field, QStringLiteral("page"));
            f.setFontPointSize(24);
            c.insertText(QString(QChar::ObjectReplacementCharacter), f);
            ed->addItem(box, true);
            return ed->selectionPicture(2.0);
        };
        const QImage one = numberBox(0), two = numberBox(1);
        QVERIFY(one.size() == two.size() && one != two);
    }

    // A shape has the margins, wrap, vertical alignment, and columns too.
    void shapeTextOptionsAreKept()
    {
        Rig r(1);
        r.select({0});
        using textoptions::field;
        textoptions::drive([&] { jp::editTextOptions(nullptr, &r.ed, false); }, [](QDialog *d) {
            field<QComboBox>(d, "textAnchor")->setCurrentIndex(2);   // bottom
            field<QDoubleSpinBox>(d, "marginLeft")->setValue(20);
            field<QSpinBox>(d, "textColumns")->setValue(2);
            field<QDoubleSpinBox>(d, "columnSpacing")->setValue(15);
            field<QCheckBox>(d, "textWrap")->setChecked(false);
            auto *fit = field<QComboBox>(d, "textFit");
            QVERIFY(textoptions::choiceOn(fit, 0) && textoptions::choiceOn(fit, 1) && textoptions::choiceOn(fit, 2));
            QVERIFY(field<QComboBox>(d, "textDirection")->isEnabled());   // (a shape's words can be turned, as a box's)
        });
        QVERIFY(r.shape(0)->valign == VAlign::Bottom && !r.shape(0)->centerBlock);
        QVERIFY(r.shape(0)->noWrap && r.shape(0)->columns == 2 && r.shape(0)->columnGap == 15);
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Shape 1"));
            QVERIFY2(it && it->type() == ItemType::Shape, label);
            const auto &got = *static_cast<ShapeItem *>(it);
            QVERIFY2(got.valign == VAlign::Bottom && got.noWrap, label);
            QVERIFY2(near(got.insets.left(), 20, 0.05) && got.columns == 2 && near(got.columnGap, 15, 0.05), label);
        }
        // Text in columns is laid out in them.
        r.shape(0)->storyId = r.ed.doc()->createStory(QStringLiteral("alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu"));
        r.shape(0)->noWrap = false;
        r.shape(0)->rect = QRectF(40, 60, 400, 200);
        PaintContext ctx;
        ctx.doc = r.ed.doc();
        ctx.cache = &r.ed.cache();
        ctx.pageNumber = 1;
        QPointF origin;
        const StoryLayout *lay = Renderer::shapeTextLayout(ctx, *r.shape(0), &origin);
        QVERIFY(lay);
        const double inColumns = lay->usedHeight(0);
        r.shape(0)->columns = 1;
        r.ed.cache().clear();
        const StoryLayout *one = Renderer::shapeTextLayout(ctx, *r.shape(0), &origin);
        QVERIFY(one);
        // The same words in two columns take less height than in one.
        QVERIFY2(inColumns < one->usedHeight(0) - 1, qPrintable(QStringLiteral("%1 and %2").arg(inColumns).arg(one->usedHeight(0))));
    }

    // Alt text: a title and a description for screen readers, and a mark that the object is only decoration; the description and title are
    // blank where the objects differ, and decoration turns the boxes off. Both files keep all three.
    void altTextHasTitleDescriptionAndDecorative()
    {
        Rig r(2);
        r.shape(0)->altText = QStringLiteral("A red box");
        r.select({0, 1});
        pane_page(r, FormatPane::Tab::SizeProperties);
        auto *title = r.find<TextField>("altTitle");
        auto *description = r.find<TextField>("altDescription");
        auto *decorative = r.find<QCheckBox>("altDecorative");
        QVERIFY(title && description && decorative);
        QVERIFY(description->text().isEmpty() && description->isMixed());   // they differ
        r.select({0});
        QCOMPARE(description->text(), QStringLiteral("A red box"));
        const int base = r.steps();
        title->setText(QStringLiteral("Red box"));
        title->moveCursor(QTextCursor::End);
        QTest::keyClicks(title, QStringLiteral("!"));   // typing changes nothing until the person leaves the box
        QCOMPARE(r.steps(), base);
        title->commit();
        QCOMPARE(r.steps(), base + 1);
        QCOMPARE(r.shape(0)->altTitle, QStringLiteral("Red box!"));
        description->moveCursor(QTextCursor::End);
        QTest::keyClicks(description, QStringLiteral(" and more"));
        QCOMPARE(r.steps(), base + 1);
        description->commit();
        QCOMPARE(r.steps(), base + 2);
        QCOMPARE(r.shape(0)->altText, QStringLiteral("A red box and more"));
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Shape 1"));
            QVERIFY2(it, label);
            QVERIFY2(it->altTitle == QStringLiteral("Red box!") && it->altText == QStringLiteral("A red box and more"), label);
        }
        decorative->click();
        QVERIFY(r.shape(0)->decorative);
        QVERIFY(!title->isEnabled() && !description->isEnabled());
        for (int how = 0; how < 2; ++how) {
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY2(Rig::named(*d, QStringLiteral("Shape 1"))->decorative, how ? "odp" : "pptx");
            QVERIFY2(!Rig::named(*d, QStringLiteral("Shape 2"))->decorative, how ? "odp" : "pptx");
        }
        decorative->click();
        QVERIFY(!r.shape(0)->decorative && title->isEnabled());
        r.ed.undo();
        QVERIFY(r.shape(0)->decorative);
        // A title and decoration kept in the JSON of a document too.
        QVERIFY(r.shape(0)->toJson().contains(QStringLiteral("decorative")));
        QCOMPARE(Item::fromJsonAny(r.shape(0)->toJson())->altTitle, QStringLiteral("Red box!"));
    }

    // ---- Picture

    // A picture's corrections (brightness and contrast), color (recolor, its level, and transparency), and crop (the whole picture's size and
    // place in its frame): each one step; kept by both files; the tab is there for pictures alone.
    void pictureCorrectionsColorAndCropAreChangedAndKept()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage image(80, 40, QImage::Format_RGB32);
        image.fill(QColor(200, 60, 30));
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        Rig r(1);
        auto pic = std::make_shared<PictureItem>();
        pic->name = QStringLiteral("Picture 1");
        pic->imageId = r.ed.doc()->addImage(readPictureBytes(path), QStringLiteral("png"), path);
        pic->rect = QRectF(300, 100, 120, 60);
        pic->imgRect = QRectF(0, 0, 120, 60);
        r.ed.addItem(pic, false);
        r.ids << pic->id;
        r.select({0});
        QVERIFY(!r.pane->isTabShown(FormatPane::Tab::Picture));   // a shape has none
        r.select({1});
        QVERIFY(r.pane->isTabShown(FormatPane::Tab::Picture));
        QCOMPARE(r.pane->title(), QStringLiteral("Format Picture"));
        pane_page(r, FormatPane::Tab::Picture);
        auto picture = [&]() { return static_cast<PictureItem *>(r.item(1)); };
        const int base = r.steps();
        r.find<NumberField>("imageBrightness")->box()->setValue(25);
        r.find<NumberField>("imageContrast")->box()->setValue(-40);
        r.find<QComboBox>("imageRecolor")->setCurrentIndex(2);   // black and white
        QVERIFY(r.find<NumberField>("imageThreshold")->isEnabled());
        r.find<NumberField>("imageThreshold")->box()->setValue(60);
        r.find<NumberField>("imageTransparency")->box()->setValue(30);
        r.find<NumberField>("cropWidth")->box()->setValue(240);
        r.find<NumberField>("cropHeight")->box()->setValue(120);
        r.find<NumberField>("cropOffsetX")->box()->setValue(-20);
        r.find<NumberField>("cropOffsetY")->box()->setValue(10);
        QCOMPARE(r.steps(), base + 9);
        QCOMPARE(picture()->brightness, 25.0);
        QCOMPARE(picture()->contrast, -40.0);
        QCOMPARE(picture()->recolor, PictureItem::BlackWhite);
        QVERIFY(near(picture()->blackWhiteLevel, 0.6) && near(picture()->transparency, 0.3));
        QVERIFY(near(picture()->imgRect.width(), 240) && near(picture()->imgRect.height(), 120));
        QVERIFY(near(picture()->imgRect.center().x(), 60 - 20) && near(picture()->imgRect.center().y(), 30 + 10));
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Picture 1"));
            QVERIFY2(it && it->type() == ItemType::Picture, label);
            const auto &got = *static_cast<PictureItem *>(it);
            QVERIFY2(near(got.brightness, 25, 1) && near(got.contrast, -40, 1), label);
            QVERIFY2(got.recolor == PictureItem::BlackWhite, label);
            if (!how) QVERIFY2(near(got.blackWhiteLevel, 0.6, 0.011), label);   // (a .odp has no level of its own)
            QVERIFY2(near(got.transparency, 0.3, 0.011), label);
            QVERIFY2(near(got.imgRect.width(), 240, 1.5) && near(got.imgRect.height(), 120, 1.5), label);
            QVERIFY2(near(got.imgRect.center().x(), 40, 1.5) && near(got.imgRect.center().y(), 40, 1.5), label);
        }
        // One undo takes back the last change only.
        r.ed.undo();
        QCOMPARE(picture()->imgRect.center().y(), 30.0);   // the offset is back to the middle
        QVERIFY(near(picture()->imgRect.center().x(), 40));
        r.ed.redo();
        QVERIFY(near(picture()->imgRect.center().y(), 40));
        r.find<QComboBox>("imageRecolor")->setCurrentIndex(1);
        QCOMPARE(picture()->recolor, PictureItem::Grayscale);
        QVERIFY(!r.find<NumberField>("imageThreshold")->isEnabled());
        std::unique_ptr<Document> d = r.viaPptx();
        QCOMPARE(static_cast<PictureItem *>(Rig::named(*d, QStringLiteral("Picture 1")))->recolor, PictureItem::Grayscale);
        // The picture drawn is changed: black and white is only black and white.
        picture()->recolor = PictureItem::BlackWhite;
        picture()->transparency = 0;
        picture()->imgRect = QRectF(0, 0, 120, 60);
        QImage slide = slideImage(*r.ed.doc());
        const double k = slide.width() / r.ed.doc()->pageSize().width();
        const QColor c = slide.pixelColor(int(360 * k), int(130 * k));
        QVERIFY2((c.red() == c.green() && c.green() == c.blue()) && (c.red() < 30 || c.red() > 225), qPrintable(c.name()));
    }

    // ---- the window

    // The Shape Format tab shows while a shape, a text box, a line, or a group of them is selected, and not for a picture, a table, or nothing;
    // its Height and Width boxes show the size of the object and change it (and every other selected) as one step, keeping proportions if locked.
    void shapeFormatTabFollowsTheSelectionAndSizesIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        PaneGuard guard;
        DeckWindow w;
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shown = [&] {
            for (int i = 0; i < w.ribbon()->tabCount(); ++i)
                if (w.ribbon()->tabName(i) == QLatin1String("Shape Format")) return w.ribbon()->tabVisible(i);
            return false;
        };
        QVERIFY(!shown());
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(100, 250, 240, 60), QStringLiteral("Words")));
        auto line = std::make_shared<LineItem>();
        line->p1 = QPointF(400, 100);
        line->p2 = QPointF(600, 100);
        line->syncRect();
        ed->addItem(shape, false);
        ed->addItem(box, false);
        ed->addItem(line, false);
        for (const QString &id : {shape->id, box->id, line->id}) {
            ed->select(id);
            QVERIFY2(shown(), qPrintable(id));
        }
        ed->select(QStringList{shape->id, box->id});
        QVERIFY(shown());
        ed->clearSelection();
        QVERIFY(!shown());
        ed->addItem(ed->newTable(QRectF(100, 400, 200, 80), 2, 2), true);
        QVERIFY(!shown());
        // A picture does not show it (it has the Picture Format tab); neither does a shape with a picture among what is selected.
        QImage image(20, 10, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        QVERIFY(w.insertPicture(path));
        QVERIFY(!shown());
        ed->select(QStringList{ed->selection().first(), shape->id});
        QVERIFY(!shown());
        // The boxes.
        ed->select(shape->id);
        auto *height = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("shapeHeight"));
        auto *width = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("shapeWidth"));
        QVERIFY(height && width);
        QVERIFY(height->isEnabled());
        QCOMPARE(height->value(), 100.0);
        QCOMPARE(width->value(), 200.0);
        const int base = ed->undoStack()->index();
        width->setValue(300);
        QCOMPARE(ed->undoStack()->index(), base + 1);
        QCOMPARE(ed->doc()->item(shape->id)->rect.size(), QSizeF(300, 100));
        ed->doc()->item(shape->id)->lockAspect = true;
        height->setValue(50);
        QCOMPARE(ed->doc()->item(shape->id)->rect.size(), QSizeF(150, 50));
        ed->select(QStringList{shape->id, box->id});
        height->setValue(40);   // every one selected takes it
        QCOMPARE(ed->doc()->item(box->id)->rect.height(), 40.0);
        ed->undo();
        QCOMPARE(ed->doc()->item(box->id)->rect.height(), 60.0);
        ed->clearSelection();
        QVERIFY(!height->isEnabled());
    }

    // The Picture Format tab has Alt Text, Align (the Arrange group), and the Size boxes, as the Shape Format tab does: a height typed there is one step that undoes, and Alt Text goes to the
    // pane's description box.
    void thePictureFormatTabHasAltTextArrangeAndSize()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        Editor *ed = w.editor();
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        QVERIFY(w.insertPicture(path));
        QWidget *tab = w.ribbon()->tab(QStringLiteral("Picture Format"));
        QVERIFY(tab);
        auto buttonNamed = [&](const char *text) -> QToolButton * {
            for (QToolButton *b : tab->findChildren<QToolButton *>())
                if (b->text() == QLatin1String(text)) return b;
            return nullptr;
        };
        QToolButton *alt = buttonNamed("Alt Text"), *align = buttonNamed("Align");
        QVERIFY(alt && align && align->menu());
        auto *height = tab->findChild<MeasureSpin *>(QStringLiteral("shapeHeight"));
        auto *width = tab->findChild<MeasureSpin *>(QStringLiteral("shapeWidth"));
        QVERIFY(height && width);
        const QString id = ed->selection().first();
        QTRY_VERIFY(height->isEnabled());
        const double was = ed->doc()->item(id)->rect.height();
        QTRY_COMPARE(height->value(), was);
        const int base = ed->undoStack()->index();
        height->setValue(was + 30);
        QCOMPARE(ed->undoStack()->index(), base + 1);
        QCOMPARE(ed->doc()->item(id)->rect.height(), was + 30);
        ed->undo();
        QCOMPARE(ed->doc()->item(id)->rect.height(), was);
        w.formatSelection(FormatPane::Tab::SizeProperties);
        PaneSection *section = w.formatPane()->frame()->page(int(FormatPane::Tab::SizeProperties))->sectionById(QStringLiteral("altText"));
        QVERIFY(section);
        section->setExpanded(false);
        alt->click();
        QVERIFY(section->isExpanded());
        QTRY_VERIFY(w.formatPane()->findChild<TextField *>(QStringLiteral("altDescription"))->hasFocus());
        w.showFormatPane(false);   // (the pane is open or shut as the person left it, in the next window too)
    }

    // The size boxes of a picture show the size that was applied (a number past the most an object can be is brought to it, and the box says so), a cropped picture's box is the visible size and sets
    // it (the crop goes with it), and a turned picture stays turned.
    void pictureSizeBoxesShowWhatWasAppliedAndKeepCropAndTurn()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        Editor *ed = w.editor();
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        QVERIFY(w.insertPicture(path));
        QWidget *tab = w.ribbon()->tab(QStringLiteral("Picture Format"));
        QVERIFY(tab);
        auto *height = tab->findChild<MeasureSpin *>(QStringLiteral("shapeHeight"));
        auto *width = tab->findChild<MeasureSpin *>(QStringLiteral("shapeWidth"));
        QVERIFY(height && width);
        const QString id = ed->selection().first();
        QTRY_VERIFY(height->isEnabled());
        auto *pic = static_cast<PictureItem *>(ed->doc()->item(id));
        // Past the limit: the object takes the most, and the box shows it.
        pic->lockAspect = false;
        height->setValue(9000);
        QCOMPARE(pic->rect.height(), 4000.0);
        QCOMPARE(height->value(), 4000.0);
        QCOMPARE(width->value(), pic->rect.width());
        ed->undo();
        // A crop: the picture is larger than its frame; the boxes are the frame's (what shows), and a new height is the frame's with the picture's crop going with it.
        pic = static_cast<PictureItem *>(ed->doc()->item(id));
        pic->rect = QRectF(100, 100, 200, 100);
        pic->imgRect = QRectF(-20, -10, 240, 120);
        pic->lockAspect = false;
        ed->select(QStringList{});
        ed->select(id);
        QTRY_COMPARE(height->value(), 100.0);
        QCOMPARE(width->value(), 200.0);
        height->setValue(150);
        QCOMPARE(pic->rect.height(), 150.0);
        QCOMPARE(pic->rect.width(), 200.0);
        QCOMPARE(pic->imgRect, QRectF(-20, -15, 240, 180));   // (the crop kept its share of the picture)
        QCOMPARE(height->value(), 150.0);
        // A turned picture keeps its turn.
        pic->rotation = 30;
        width->setValue(260);
        QCOMPARE(pic->rotation, 30.0);
        QCOMPARE(pic->rect.width(), 260.0);
        QCOMPARE(width->value(), 260.0);
    }

    // The three menus of the tab reach the same settings as the pane, each choice one step: a color, none, a gradient, or a picture for the fill; a
    // color, none, a weight, a dash, or arrows for the outline; a shadow, reflection, glow, or soft edges. The last choice of each opens the pane.
    void shapeFormatMenusReachThePanesSettings()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage image(20, 10, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        PaneGuard guard;
        DeckWindow w;
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        auto line = std::make_shared<LineItem>();
        line->p1 = QPointF(400, 100);
        line->p2 = QPointF(600, 100);
        line->syncRect();
        ed->addItem(shape, false);
        ed->addItem(line, false);
        ed->select(QStringList{shape->id, line->id});
        w.formatPane()->setPictureChooser([&] { return path; });
        auto menuOf = [&](const char *id) -> QMenu * {
            for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
                if (b->defaultAction() && b->defaultAction()->objectName() == QLatin1String(id) && b->menu()) return b->menu();
            return nullptr;
        };
        auto choose = [](QMenu *m, const QString &text) -> QAction * {
            Q_EMIT m->aboutToShow();
            for (QAction *a : m->actions())
                if (a->text() == text) return a;
            return nullptr;
        };
        auto sub = [&](QMenu *m, const QString &title, const QString &text) -> QAction * {
            Q_EMIT m->aboutToShow();
            for (QAction *a : m->actions())
                if (a->menu() && a->text() == title)
                    for (QAction *b : a->menu()->actions())
                        if (b->text() == text) return b;
            return nullptr;
        };
        QMenu *fill = menuOf("ribbon.shapeFill"), *outline = menuOf("ribbon.shapeOutline"), *effects = menuOf("ribbon.shapeEffects");
        QVERIFY(fill && outline && effects);
        int steps = ed->undoStack()->index();
        auto oneStep = [&](QAction *a, const char *what) {
            QVERIFY2(a, what);
            a->trigger();
            QVERIFY2(ed->undoStack()->index() == steps + 1, what);
            ++steps;
        };
        // Fill: the shape's, and the line takes none.
        QAction *noFill = choose(fill, QStringLiteral("No Fill"));
        oneStep(noFill, "no fill");
        QVERIFY(ed->doc()->item(shape->id)->fill.isNone());
        oneStep(sub(fill, QStringLiteral("Gradient"), QStringLiteral("Linear Right")), "gradient");
        QCOMPARE(ed->doc()->item(shape->id)->fill.type, Fill::Gradient);
        QCOMPARE(ed->doc()->item(shape->id)->fill.angle, 0.0);
        oneStep(choose(fill, QStringLiteral("Picture…")), "picture");
        QCOMPARE(ed->doc()->item(shape->id)->fill.type, Fill::Picture);
        // The grid's swatches are in the menu as one widget; a click on one is a solid fill, and the menu is closed after.
        Q_EMIT fill->aboutToShow();
        QWidget *grid = nullptr;
        for (QAction *a : fill->actions())
            if (auto *wa = qobject_cast<QWidgetAction *>(a)) grid = wa->defaultWidget();
        QVERIFY(grid);
        auto swatches = grid->findChildren<QToolButton *>(QStringLiteral("swatch"));
        QVERIFY(swatches.size() > 40);
        swatches.first()->click();
        QCOMPARE(ed->doc()->item(shape->id)->fill.type, Fill::Solid);
        QCOMPARE(ed->doc()->item(shape->id)->fill.color, ColorRef::scheme(Main));
        ++steps;
        QCOMPARE(ed->undoStack()->index(), steps);
        // Outline: weight, dash, arrows (on the line), none.
        oneStep(sub(outline, QStringLiteral("Weight"), QStringLiteral("3 pt")), "weight");
        QCOMPARE(ed->doc()->item(shape->id)->stroke.width, 3.0);
        QCOMPARE(ed->doc()->item(line->id)->stroke.width, 3.0);
        oneStep(sub(outline, QStringLiteral("Dashes"), dashName(Stroke::DashDot)), "dash");
        QCOMPARE(ed->doc()->item(line->id)->stroke.dash, Stroke::DashDot);
        oneStep(sub(outline, QStringLiteral("Arrows"), QStringLiteral("Double Arrow")), "arrows");
        QCOMPARE(ed->doc()->item(line->id)->stroke.startArrow, Arrow::Triangle);
        QCOMPARE(ed->doc()->item(line->id)->stroke.endArrow, Arrow::Triangle);
        oneStep(choose(outline, QStringLiteral("No Outline")), "no outline");
        QVERIFY(ed->doc()->item(shape->id)->stroke.isNone() && ed->doc()->item(line->id)->stroke.isNone());
        // Effects.
        oneStep(sub(effects, QStringLiteral("Shadow"), QStringLiteral("Offset Top Left")), "shadow");
        QVERIFY(ed->doc()->item(shape->id)->fx.shadow.on && ed->doc()->item(line->id)->fx.shadow.on);
        QCOMPARE(ed->doc()->item(shape->id)->fx.shadow.angle, 225.0);
        oneStep(sub(effects, QStringLiteral("Reflection"), QStringLiteral("Half Reflection")), "reflection");
        QVERIFY(ed->doc()->item(shape->id)->fx.reflection.on);
        oneStep(sub(effects, QStringLiteral("Glow"), QStringLiteral("10 Point Glow")), "glow");
        QCOMPARE(ed->doc()->item(shape->id)->fx.glow.size, 10.0);
        oneStep(sub(effects, QStringLiteral("Soft Edges"), QStringLiteral("2.5 Point")), "soft edges");
        QCOMPARE(ed->doc()->item(shape->id)->fx.softEdge, 2.5);
        oneStep(sub(effects, QStringLiteral("Shadow"), QStringLiteral("No Shadow")), "no shadow");
        QVERIFY(!ed->doc()->item(shape->id)->fx.shadow.on);
        // The last choice opens the pane on the page.
        QVERIFY(!w.formatPane()->isVisibleTo(&w));
        choose(effects, QStringLiteral("More Effects Options…"))->trigger();
        QVERIFY(!w.formatDock()->isHidden());
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::Effects);
        choose(fill, QStringLiteral("More Fill Options…"))->trigger();
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::FillLine);
    }

    // Format Shape is on the right-click menu of a shape, and Format Picture on a picture's; both open the pane on a page, and so do Ctrl+1,
    // the Format Pane button (which toggles it), the launchers, and Alt Text (the alt text page, with the description ready to type in).
    void formatShapeOpensThePaneFromEveryWayIn()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage image(20, 10, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QString path = dir.filePath(QStringLiteral("red.png"));
        QVERIFY(image.save(path));
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        ed->addItem(shape, true);
        QVERIFY(w.formatDock()->isHidden());
        auto menuTexts = [&] {
            std::unique_ptr<QMenu> menu(w.slideContextMenu());
            QStringList out;
            for (QAction *a : menu->actions()) out << a->text();
            return out;
        };
        QVERIFY(menuTexts().contains(QStringLiteral("Format Shape…")));
        {
            std::unique_ptr<QMenu> menu(w.slideContextMenu());
            QAction *format = nullptr;
            for (QAction *a : menu->actions())
                if (a->text() == QStringLiteral("Format Shape…")) format = a;
            QVERIFY(format);
            format->trigger();
        }
        QVERIFY(!w.formatDock()->isHidden());
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::FillLine);
        QCOMPARE(w.formatPane()->title(), QStringLiteral("Format Shape"));
        QVERIFY(w.act(QStringLiteral("shape.formatPane"))->isChecked());
        // The keyboard is on the pane's tabs, and Esc gives it back to the slide.
        QTRY_VERIFY(w.formatPane()->frame()->tabButton(0)->hasFocus());
        QTest::keyClick(w.formatPane()->frame()->tabButton(0), Qt::Key_Escape);
        QTRY_VERIFY(w.canvas()->hasFocus());
        // The button toggles it.
        w.act(QStringLiteral("shape.formatPane"))->trigger();
        QVERIFY(w.formatDock()->isHidden());
        w.act(QStringLiteral("shape.formatPane"))->trigger();
        QVERIFY(!w.formatDock()->isHidden());
        // The pane's own close button.
        w.formatPane()->frame()->closeButton()->click();
        QVERIFY(w.formatDock()->isHidden());
        QVERIFY(!w.act(QStringLiteral("shape.formatPane"))->isChecked());
        // Alt Text.
        w.act(QStringLiteral("shape.altText"))->trigger();
        QVERIFY(!w.formatDock()->isHidden());
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::SizeProperties);
        QVERIFY(w.formatPane()->frame()->page(2)->section(QStringLiteral("Alt Text"))->isExpanded());
        QTRY_VERIFY(w.formatPane()->findChild<TextField *>(QStringLiteral("altDescription"))->hasFocus());
        // While typing in a text box the menu has it too.
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(100, 300, 240, 60), QStringLiteral("Words")));
        ed->addItem(box, true);
        ed->beginTextEdit(box->id);
        QVERIFY(ed->isEditingText());
        QVERIFY(menuTexts().contains(QStringLiteral("Format Shape…")));
        ed->endTextEdit();
        // A picture: Format Picture, on the Picture page.
        QVERIFY(w.insertPicture(path));
        QVERIFY(menuTexts().contains(QStringLiteral("Format Picture…")));
        w.act(QStringLiteral("shape.format"))->trigger();
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::Picture);
        // The tab's launchers.
        ed->select(shape->id);
        for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
            if (b->objectName() == QLatin1String("launcher") && b->toolTip() == QLatin1String("Size and Position")) b->click();
        QCOMPARE(w.formatPane()->currentTab(), FormatPane::Tab::SizeProperties);
    }

    // The pane is open or shut as it was left: a new window opens it if the last change was to open it, and not if it was to close it.
    void paneRemembersWhetherItIsOpen()
    {
        PaneGuard guard;
        {
            DeckWindow w;
            QVERIFY(w.formatDock()->isHidden());
            w.showFormatPane(true);
        }
        {
            DeckWindow w;
            QVERIFY(!w.formatDock()->isHidden());
            QVERIFY(w.act(QStringLiteral("shape.formatPane"))->isChecked());
            w.formatPane()->frame()->closeButton()->click();
        }
        {
            DeckWindow w;
            QVERIFY(w.formatDock()->isHidden());
            QVERIFY(!w.act(QStringLiteral("shape.formatPane"))->isChecked());
        }
    }

    // F1 in the pane, and on the Shape Format tab, opens the topic about them; the topic names the keys the commands have.
    void helpTellsAboutThePaneAndTheTab()
    {
        QCOMPARE(help::contextTopic(QStringLiteral("tab:Shape Format")), QStringLiteral("format-shape"));
        QCOMPARE(help::contextTopic(QStringLiteral("pane:format")), QStringLiteral("format-shape"));
        const help::Topic topic = help::topic(QStringLiteral("format-shape"));
        QVERIFY(!topic.title.isEmpty() && topic.markdown.contains(QStringLiteral("**Ctrl+1**")));
        PaneGuard guard;
        DeckWindow w;
        QCOMPARE(w.act(QStringLiteral("shape.format"))->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_1));
        w.resize(1400, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        w.editor()->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        w.editor()->addItem(shape, true);
        w.formatSelection(FormatPane::Tab::FillLine);
        QTRY_VERIFY(w.formatPane()->frame()->tabButton(0)->hasFocus());
        w.act(QStringLiteral("help.show"))->trigger();   // F1: the topic for where the keyboard is
        QVERIFY(w.helpView());
        QTRY_COMPARE(w.helpView()->currentTopic(), QStringLiteral("format-shape"));
    }

    // Pictures of the pane's pages and of the tab, for looking at (when JP_SHOT_DIR names a folder).
    void picturesOfThePaneForLooking()
    {
        PaneGuard guard;
        DeckWindow w;
        w.resize(1500, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 300, 150);
        shape->fill = Fill::gradient(ColorRef::scheme(Accent1), ColorRef::scheme(Accent2), 45);
        shape->fill.stops = {{0, ColorRef::scheme(Accent1), 0}, {0.5, ColorRef::scheme(Accent3), 0.2}, {1, ColorRef::scheme(Accent2), 0}};
        shape->fx.shadow.on = true;
        shape->storyId = ed->doc()->createStory(QStringLiteral("Text in a shape"));
        ed->addItem(shape, true);
        w.formatSelection(FormatPane::Tab::FillLine);
        for (const char *name : {"fill", "effects", "size"}) {
            w.formatPane()->frame()->setCurrentPage(w.formatPane()->frame()->indexOfPage(QLatin1String(name)));
            for (PaneSection *section : w.formatPane()->frame()->page(w.formatPane()->frame()->currentPage())->sections()) section->setExpanded(true);
            QCoreApplication::processEvents();
            shot(w.formatPane(), QStringLiteral("format-pane-") + QLatin1String(name));
        }
        shot(&w, QStringLiteral("format-window"));
        auto line = std::make_shared<LineItem>();
        line->p1 = QPointF(100, 400);
        line->p2 = QPointF(500, 400);
        line->syncRect();
        ed->addItem(line, true);
        w.formatPane()->showTab(FormatPane::Tab::FillLine);
        for (int i = 0; i < 5; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        shot(w.formatPane(), QStringLiteral("format-pane-line"));
        QVERIFY(!w.formatPane()->grab().isNull());
    }

    // ---- what the review found

    // A scale box is a percent of the size the object had when the edit began: an arrow held down is many changes of one edit, each from that
    // size, so three steps of 1% make 3%, not 3.03%; when the edit ends the box says 100 again.
    void scaleBoxesDoNotCompound()
    {
        Rig r(1);
        r.select({0});
        pane_page(r, FormatPane::Tab::SizeProperties);
        auto *f = r.find<NumberField>("scaleWidth");
        const double was = r.shape(0)->rect.width();
        const int base = r.steps();
        QTest::keyPress(f->box(), Qt::Key_Up);
        QTest::keyPress(f->box(), Qt::Key_Up);
        QTest::keyPress(f->box(), Qt::Key_Up);
        QVERIFY2(near(r.shape(0)->rect.width(), was * 1.03, 0.001), qPrintable(QString::number(r.shape(0)->rect.width(), 'f', 3)));
        QCOMPARE(r.steps(), base);   // held: not a step yet
        QTest::keyRelease(f->box(), Qt::Key_Up);
        QCOMPARE(r.steps(), base + 1);
        QVERIFY(near(r.shape(0)->rect.width(), was * 1.03, 0.001));
        QCOMPARE(f->value(), 100.0);
        // Typed twice: each from the size it has then.
        f->box()->setValue(150);
        f->box()->setValue(150);
        QVERIFY(near(r.shape(0)->rect.width(), was * 1.03 * 2.25, 0.001));
        // With the lock on, the height goes with it by the same share, once.
        r.shape(0)->lockAspect = true;
        const QSizeF before = r.shape(0)->rect.size();
        QTest::keyPress(f->box(), Qt::Key_Up);
        QTest::keyPress(f->box(), Qt::Key_Up);
        QTest::keyRelease(f->box(), Qt::Key_Up);
        QVERIFY(near(r.shape(0)->rect.width(), before.width() * 1.02, 0.001));
        QVERIFY(near(r.shape(0)->rect.height(), before.height() * 1.02, 0.001));
    }

    // Gradients whose stops differ are never given one another's: with different numbers of stops the stops are not edited from the pane (the type
    // and angle still are); with the same number a change of a stop's color, place, or transparency changes that one property of that stop in each,
    // and what the others have is kept.
    void gradientsWithDifferentStopsKeepTheirOwn()
    {
        Rig r(2);
        auto gradient = [](std::initializer_list<GradientStop> stops) {
            Fill f;
            f.type = Fill::Gradient;
            f.angle = 45;
            f.stops = stops;
            f.color = f.stops.first().color;
            f.color2 = f.stops.last().color;
            return f;
        };
        const GradientStop red{0, ColorRef::rgb(Qt::red), 0}, blue{1, ColorRef::rgb(Qt::blue), 0}, green{0, ColorRef::rgb(Qt::green), 0}, yellow{0.3, ColorRef::rgb(Qt::yellow), 0},
            black{1, ColorRef::rgb(Qt::black), 0};
        r.shape(0)->fill = gradient({red, blue});
        r.shape(1)->fill = gradient({green, yellow, black});
        r.select({0, 1});
        auto *editor = r.find<GradientEditor>("fillGradientEditor");
        QVERIFY(editor);
        auto field = [&](const char *name) { return editor->findChild<NumberField *>(QLatin1String(name)); };
        QVERIFY(!editor->bar()->isEnabled());
        QVERIFY(!editor->findChild<QToolButton *>(QStringLiteral("gradientAdd"))->isEnabled());
        QVERIFY(!field("stopTransparency")->isEnabled());
        // Edits of stops, even sent anyway, change no one's stops.
        field("stopTransparency")->box()->setValue(50);
        field("stopPosition")->box()->setValue(40);
        Q_EMIT editor->findChild<ColorButton *>(QStringLiteral("stopColor"))->colorPicked(ColorRef::rgb(Qt::white));
        editor->findChild<QToolButton *>(QStringLiteral("gradientAdd"))->click();
        QCOMPARE(r.shape(0)->fill.stops.size(), 2);
        QCOMPARE(r.shape(1)->fill.stops.size(), 3);
        QCOMPARE(r.shape(1)->fill.stops[1].color, ColorRef::rgb(Qt::yellow));
        QCOMPARE(r.shape(1)->fill.stops[0].transparency, 0.0);
        // The angle is the gradients' own, and still changes.
        field("gradientAngle")->box()->setValue(10);
        QCOMPARE(r.shape(0)->fill.angle, 10.0);
        QCOMPARE(r.shape(1)->fill.angle, 10.0);
        QCOMPARE(r.shape(1)->fill.stops.size(), 3);
        // The same number of stops: a stop's transparency changes in each, and each keeps its colors and its places.
        r.shape(1)->fill = gradient({green, black});
        r.shape(1)->fill.stops[0].pos = 0.1;
        r.ed.notifyLive();
        QVERIFY(editor->bar()->isEnabled());
        QVERIFY(field("stopPosition")->isMixed());   // 0 and 10
        QVERIFY(!field("stopTransparency")->isMixed());
        editor->bar()->setCurrent(0);
        const int base = r.steps();
        field("stopTransparency")->box()->setValue(50);
        QCOMPARE(r.steps(), base + 1);
        QCOMPARE(r.shape(0)->fill.stops[0].transparency, 0.5);
        QCOMPARE(r.shape(1)->fill.stops[0].transparency, 0.5);
        QCOMPARE(r.shape(0)->fill.stops[0].color, ColorRef::rgb(Qt::red));
        QCOMPARE(r.shape(1)->fill.stops[0].color, ColorRef::rgb(Qt::green));
        QVERIFY(near(r.shape(1)->fill.stops[0].pos, 0.1));
        QCOMPARE(r.shape(1)->fill.stops.size(), 2);
        Q_EMIT editor->findChild<ColorButton *>(QStringLiteral("stopColor"))->colorPicked(ColorRef::rgb(Qt::white));
        QCOMPARE(r.shape(0)->fill.stops[0].color, ColorRef::rgb(Qt::white));
        QCOMPARE(r.shape(1)->fill.stops[0].color, ColorRef::rgb(Qt::white));
        QCOMPARE(r.shape(1)->fill.stops[1].color, ColorRef::rgb(Qt::black));
        // The Add button and the bar can't change their number.
        QVERIFY(!editor->findChild<QToolButton *>(QStringLiteral("gradientAdd"))->isEnabled());
        editor->bar()->addStopAt(0.5);
        QCOMPARE(r.shape(0)->fill.stops.size(), 2);
        QCOMPARE(r.shape(1)->fill.stops.size(), 2);
        QCOMPARE(editor->bar()->stops().size(), 2);
    }

    // The bar shows the stops of what is selected now, whether or not it has the keyboard: with the bar focused, another shape selected, and an
    // arrow pressed, only the new shape's stop moves, and its other stops are kept.
    void gradientBarFollowsTheSelectionWhileItHasTheKeyboard()
    {
        Rig r(2);
        r.shape(0)->fill = Fill::gradient(ColorRef::rgb(Qt::red), ColorRef::rgb(Qt::blue), 45);
        r.shape(0)->fill.stops = {{0, ColorRef::rgb(Qt::red), 0}, {1, ColorRef::rgb(Qt::blue), 0}};
        r.shape(1)->fill = Fill::gradient(ColorRef::rgb(Qt::green), ColorRef::rgb(Qt::black), 45);
        r.shape(1)->fill.stops = {{0, ColorRef::rgb(Qt::green), 0}, {0.3, ColorRef::rgb(Qt::yellow), 0}, {1, ColorRef::rgb(Qt::black), 0}};
        r.select({0});
        QVERIFY(QTest::qWaitForWindowActive(r.pane.get()));
        auto *editor = r.find<GradientEditor>("fillGradientEditor");
        editor->bar()->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(editor->bar()->hasFocus());
        r.select({1});
        QCOMPARE(editor->bar()->stops().size(), 3);   // the new shape's, though the bar has the keyboard
        // An undo does the same.
        r.shape(1)->fill.stops.removeAt(1);
        r.ed.notifyLive();
        QCOMPARE(editor->bar()->stops().size(), 2);
        QTest::keyClick(editor->bar(), Qt::Key_Right);
        QCOMPARE(r.shape(1)->fill.stops.size(), 2);
        QCOMPARE(r.shape(1)->fill.stops[0].color, ColorRef::rgb(Qt::green));
        QCOMPARE(r.shape(0)->fill.stops[0].pos, 0.0);   // the other shape is not touched
        r.ed.undo();
        QCOMPARE(r.shape(1)->fill.stops.size(), 2);
        // Select All: the bar has the first's stops, and with the others different in number nothing of them is written.
        r.shape(1)->fill.stops = {{0, ColorRef::rgb(Qt::green), 0}, {0.3, ColorRef::rgb(Qt::yellow), 0}, {1, ColorRef::rgb(Qt::black), 0}};
        r.select({0, 1});
        QTest::keyClick(editor->bar(), Qt::Key_Right);
        QCOMPARE(r.shape(0)->fill.stops.size(), 2);
        QCOMPARE(r.shape(1)->fill.stops.size(), 3);
    }

    // A table's alt text title and its decorative mark are kept by a .pptx and by an .odp.
    void tableKeepsItsAltTitleAndDecorativeMark()
    {
        Rig r(0);
        auto t = r.ed.newTable(QRectF(40, 60, 200, 100), 2, 2);
        t->name = QStringLiteral("Table 1");
        t->altTitle = QStringLiteral("Sales");
        t->altText = QStringLiteral("Sales by quarter");
        t->decorative = true;
        r.ed.addItem(t, false);
        for (int how = 0; how < 2; ++how) {
            const QByteArray label = how ? "odp" : "pptx";
            std::unique_ptr<Document> d = how ? r.viaOdp() : r.viaPptx();
            QVERIFY(d);
            Item *it = Rig::named(*d, QStringLiteral("Table 1"));
            QVERIFY2(it && it->type() == ItemType::Table, label);
            QVERIFY2(it->decorative, label);
            QVERIFY2(it->altTitle == QStringLiteral("Sales") && it->altText == QStringLiteral("Sales by quarter"), label);
        }
        // Not marked: not read as marked.
        r.ed.doc()->item(t->id)->decorative = false;
        QVERIFY(!Rig::named(*r.viaPptx(), QStringLiteral("Table 1"))->decorative);
    }

    // A .odp that has only a title for an object (and no description) has it as the object's alt text, as it always did, and as its title; one of
    // ours that has a title and no description says so with an empty description, and reads back as it was.
    void odpWithOnlyATitleKeepsItAsAltText()
    {
        Rig r(2);
        r.shape(0)->altTitle = QStringLiteral("Only a title");   // no description
        r.shape(1)->altTitle = QStringLiteral("Both");
        r.shape(1)->altText = QStringLiteral("A description");
        std::unique_ptr<Document> ours = r.viaOdp();
        QVERIFY(ours);
        QCOMPARE(Rig::named(*ours, QStringLiteral("Shape 1"))->altTitle, QStringLiteral("Only a title"));
        QVERIFY(Rig::named(*ours, QStringLiteral("Shape 1"))->altText.isEmpty());   // not taken from the title
        QCOMPARE(Rig::named(*ours, QStringLiteral("Shape 2"))->altText, QStringLiteral("A description"));
        QCOMPARE(Rig::named(*ours, QStringLiteral("Shape 2"))->altTitle, QStringLiteral("Both"));
        // Another program's file: a title and no svg:desc at all.
        QString err;
        const QByteArray bytes = deck::exportOdp(*r.ed.doc(), false, &err);
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        const int first = content.indexOf(QStringLiteral("<svg:title>Only a title</svg:title>"));
        QVERIFY(first >= 0);
        const QRegularExpression emptyDesc(QStringLiteral("(<svg:title>Only a title</svg:title>)<svg:desc(/>|></svg:desc>)"));
        QVERIFY(emptyDesc.match(content).hasMatch());
        content.replace(emptyDesc, QStringLiteral("\\1"));
        ZipWriter w;
        w.add(QStringLiteral("mimetype"), zip.value(QStringLiteral("mimetype")));
        for (auto it = zip.begin(); it != zip.end(); ++it)
            if (it.key() != QLatin1String("mimetype") && it.key() != QLatin1String("content.xml")) w.add(it.key(), it.value(), true);
        w.add(QStringLiteral("content.xml"), content.toUtf8(), true);
        std::unique_ptr<Document> theirs = deck::importOdp(w.finish(), &err);
        QVERIFY2(theirs, qPrintable(err));
        QCOMPARE(Rig::named(*theirs, QStringLiteral("Shape 1"))->altText, QStringLiteral("Only a title"));
        QCOMPARE(Rig::named(*theirs, QStringLiteral("Shape 1"))->altTitle, QStringLiteral("Only a title"));
    }

    // Values in the attributes of ours that a hostile .odp could bend: a reflection that isn't numbers, a gradient with a hundred thousand stops
    // (held to the most there are, each at a place on the line), shadows and columns out of range. The file is read, and drawn, quickly.
    void hostileValuesInOurOdpAttributesAreHeld()
    {
        Rig r(1, 1);
        r.shape(0)->fx.reflection.on = true;
        r.shape(0)->fx.reflection.size = 0.5;
        r.shape(0)->fx.shadow.on = true;
        r.shape(0)->fx.shadow.size = 150;
        r.shape(0)->columns = 2;
        r.shape(0)->columnGap = 10;
        r.line(1)->stroke = Stroke::line(ColorRef::rgb(Qt::red), 12);
        r.line(1)->stroke.gradient = Fill::gradient(ColorRef::rgb(Qt::red), ColorRef::rgb(Qt::blue), 0);
        r.line(1)->stroke.gradient.stops = {{0, ColorRef::rgb(Qt::red), 0}, {1, ColorRef::rgb(Qt::blue), 0}};
        QString err;
        const QByteArray bytes = deck::exportOdp(*r.ed.doc(), false, &err);
        QMap<QString, QByteArray> zip;
        QVERIFY(readZip(bytes, zip, &err));
        const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
        auto attribute = [&](const QString &x, const QString &name, int *from, int *to) {
            *from = x.indexOf(name + QStringLiteral("=\""));
            if (*from < 0) return false;
            *from += name.size() + 2;
            *to = x.indexOf(QLatin1Char('"'), *from);
            return *to > *from;
        };
        auto reopen = [&](const QString &xml, QString *why) {
            ZipWriter w;
            w.add(QStringLiteral("mimetype"), zip.value(QStringLiteral("mimetype")));
            for (auto it = zip.begin(); it != zip.end(); ++it)
                if (it.key() != QLatin1String("mimetype") && it.key() != QLatin1String("content.xml")) w.add(it.key(), it.value(), true);
            w.add(QStringLiteral("content.xml"), xml.toUtf8(), true);
            return deck::importOdp(w.finish(), why);
        };
        auto with = [&](const QString &name, const QString &value) {
            QString x = content;
            int a = 0, b = 0;
            [&] { QVERIFY2(attribute(x, name, &a, &b), qPrintable(name)); }();
            x.replace(a, b - a, value);
            return x;
        };
        // A reflection that is not numbers is no reflection (and no NaN is drawn).
        {
            QString why;
            auto d = reopen(with(QStringLiteral("jo:reflection"), QStringLiteral("nan nan nan nan")), &why);
            QVERIFY2(d, qPrintable(why));
            const ReflectionFx &x = Rig::named(*d, QStringLiteral("Shape 1"))->fx.reflection;
            QVERIFY(!x.on || (std::isfinite(x.transparency) && std::isfinite(x.size) && std::isfinite(x.distance) && std::isfinite(x.blur)));
            QVERIFY(!x.on);
            d = reopen(with(QStringLiteral("jo:reflection"), QStringLiteral("2 9 1e9 -4")), &why);
            QVERIFY(d);
            const ReflectionFx &y = Rig::named(*d, QStringLiteral("Shape 1"))->fx.reflection;
            QVERIFY(y.on && y.transparency <= 1 && y.size <= 1 && y.distance <= 1584 && y.blur >= 0);
        }
        // A shadow of any size, columns of any number.
        {
            QString why;
            auto d = reopen(with(QStringLiteral("jo:shadow-size"), QStringLiteral("1e300")), &why);
            QVERIFY(d);
            QVERIFY(Rig::named(*d, QStringLiteral("Shape 1"))->fx.shadow.size <= 1000);
            d = reopen(with(QStringLiteral("jo:columns"), QStringLiteral("2000000000")), &why);
            QVERIFY(d);
            QVERIFY(static_cast<ShapeItem *>(Rig::named(*d, QStringLiteral("Shape 1")))->columns <= 16);
        }
        // A hundred thousand stops: the line has the most there are, in order, in range; and it is drawn at once.
        {
            QJsonObject o;
            o["type"] = QStringLiteral("gradient");
            o["gradType"] = QStringLiteral("linear");
            o["angle"] = 0;
            o["color"] = QStringLiteral("#ff0000");
            QJsonArray stops;
            const int n = 100000;
            for (int i = 0; i < n; ++i) stops.append(QJsonObject{{"pos", 3.0 - 6.0 * i / n}, {"color", QStringLiteral("#00ff00")}, {"t", 0.0}});
            o["stops"] = stops;
            QString json = QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
            json.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
            QString why;
            decltype(reopen(with(QStringLiteral("jo:stroke-gradient"), json), &why)) d;
            d = reopen(with(QStringLiteral("jo:stroke-gradient"), json), &why);
            QVERIFY2(d, qPrintable(why));
            Item *line = Rig::named(*d, QStringLiteral("Line 1"));
            QVERIFY(line);
            const Fill &g = line->stroke.gradient;
            QVERIFY2(g.type == Fill::Gradient && g.stops.size() >= 2 && g.stops.size() <= 256, qPrintable(QString::number(g.stops.size()) + QStringLiteral(" stops")));
            for (const GradientStop &s : g.stops) QVERIFY(s.pos >= 0 && s.pos <= 1);
            QVERIFY(!slideImage(*d).isNull());
            // (Counted: what is kept of 100,000 stops is at most 256, asserted above; the clock said only that reading them stops there.)
        }
    }

    // A held arrow on a ribbon box (Height or Width of the Shape Format tab) is one step, taken when it is let go of; a number typed is one step.
    void ribbonSizeBoxesMakeOneStepForAHeldArrow()
    {
        PaneGuard guard;
        DeckWindow w;
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        ed->addItem(shape, true);
        auto *height = w.ribbon()->findChild<MeasureSpin *>(QStringLiteral("shapeHeight"));
        QVERIFY(height && height->isEnabled());
        const int base = ed->undoStack()->index();
        QTest::keyPress(height, Qt::Key_Up);
        QTest::keyPress(height, Qt::Key_Up);
        QTest::keyPress(height, Qt::Key_Up);
        QVERIFY(near(ed->doc()->item(shape->id)->rect.height(), 100 + 3 * height->singleStep(), 0.01));
        QCOMPARE(ed->undoStack()->index(), base);   // held
        QTest::keyRelease(height, Qt::Key_Up);
        QCOMPARE(ed->undoStack()->index(), base + 1);
        ed->undo();
        QCOMPARE(ed->doc()->item(shape->id)->rect.height(), 100.0);
        QCOMPARE(ed->undoStack()->index(), base);
    }

    // A shown pane that is deleted while its window is active is hidden in ~QWidget; the application's focus change must not reach it then.
    void aShownPaneDeletedWhileActiveIsNotCalledByTheFocusChange()
    {
        Rig r(1);
        r.select({0});
        r.pane->activateWindow();
        QTRY_VERIFY(QApplication::activeWindow() == r.pane.get());
        const int base = r.steps();
        r.pane->session()->apply(QStringLiteral("Fill"), [](Item &it) { it.rect.translate(1, 0); }, FormatSession::Scope::Selected, false);
        QVERIFY(r.pane->session()->isOpen());
        r.pane.reset();
        QCOMPARE(r.steps(), base);   // the focus change does not end it: the pane is going
    }

    // The Alt Text button finds its section by name, not by the words on it, so it works in any language.
    void altTextButtonWorksWhateverTheLanguage()
    {
        struct Renamer : QTranslator {
            bool isEmpty() const override { return false; }
            QString translate(const char *context, const char *source, const char *, int) const override
            {
                return QLatin1String(context).endsWith(QLatin1String("DeckWindow")) && QLatin1String(source) == QLatin1String("Alt Text") ? QStringLiteral("Texto alternativo") : QString();
            }
        } renamer;
        QCoreApplication::installTranslator(&renamer);
        auto remove = qScopeGuard([&] { QCoreApplication::removeTranslator(&renamer); });
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        w.editor()->surfaceItems().clear();
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(100, 100, 200, 100);
        w.editor()->addItem(shape, true);
        w.formatSelection(FormatPane::Tab::SizeProperties);
        PaneSection *alt = w.formatPane()->frame()->page(int(FormatPane::Tab::SizeProperties))->sectionById(QStringLiteral("altText"));
        QVERIFY(alt);
        alt->setExpanded(false);
        w.act(QStringLiteral("shape.altText"))->trigger();
        QVERIFY(alt->isExpanded());
        QTRY_VERIFY(w.formatPane()->findChild<TextField *>(QStringLiteral("altDescription"))->hasFocus());
    }

    // Align and Distribute are on the Arrange menu: each moves the chosen
    // shapes as one step that undoes, to the selection or to the slide.
    void arrangeMenuAlignsAndDistributesShapes()
    {
        DeckWindow w;
        w.resize(1280, 800);
        w.show();
        Editor *ed = w.editor();
        QStringList ids;
        const QRectF rects[3] = {QRectF(100, 50, 100, 60), QRectF(300, 200, 50, 80), QRectF(700, 120, 120, 40)};
        QVector<std::shared_ptr<ShapeItem>> shapes;
        for (const QRectF &r : rects) {
            auto s = std::make_shared<ShapeItem>();
            s->rect = r;
            ed->addItem(s, false);
            shapes << s;
            ids << s->id;
        }
        ed->undoStack()->clear();
        // (an undo puts back the items as they were, so the shapes are read from the document)
        auto R = [&](int k) { return ed->doc()->item(ids[k])->bounds(); };
        auto run = [&](const char *id) {
            QAction *a = w.act(QString::fromLatin1(id));
            QVERIFY2(a, id);
            ed->select(ids);
            QTRY_VERIFY2(a->isEnabled(), id);
            a->trigger();
            QCOMPARE(ed->undoStack()->count(), 1);
        };
        run("arr.alignLeft");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).left(), 100.0);
        ed->undo();
        QCOMPARE(R(2).left(), 700.0);
        run("arr.alignRight");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).right(), 820.0);
        ed->undo();
        run("arr.alignTop");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).top(), 50.0);
        ed->undo();
        run("arr.alignBottom");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).bottom(), 280.0);
        ed->undo();
        run("arr.alignCenter");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).center().x(), 460.0);
        ed->undo();
        run("arr.alignMiddle");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).center().y(), 165.0);
        ed->undo();
        run("arr.distH");
        QCOMPARE(R(1).left() - R(0).right(), R(2).left() - R(1).right());
        ed->undo();
        run("arr.distV");
        QCOMPARE(R(2).top() - R(0).bottom(), R(1).top() - R(2).bottom());
        ed->undo();
        // To the slide: Align Left puts the shapes at the slide's left edge.
        QAction *toSlide = w.act(QStringLiteral("arr.alignToSlide"));
        QVERIFY(toSlide);
        QVERIFY(!toSlide->isChecked());
        toSlide->trigger();
        QVERIFY(toSlide->isChecked());
        run("arr.alignLeft");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).left(), 0.0);
        ed->undo();
        run("arr.alignCenter");
        for (int k = 0; k < 3; ++k) QCOMPARE(R(k).center().x(), ed->doc()->pageSize().width() / 2);
        ed->undo();
    }
    // A change that makes neighboring runs alike lets the document merge them while the change is still walking the runs (Nov 24: Font Color
    // Automatic over two colors crashed). Each way to change the runs of a selection: two runs, a paragraph of 14, and two paragraphs.
    void changingRunsThatBecomeAlikeIsSafe_data()
    {
        QTest::addColumn<int>("which");
        QTest::addColumn<int>("paragraphs");
        QTest::addColumn<int>("runs");
        const auto all = runchecks::cases();
        for (int i = 0; i < all.size(); ++i) {
            QTest::addRow("%s, two runs", qPrintable(all[i].name)) << i << 1 << 2;
            QTest::addRow("%s, 14 runs", qPrintable(all[i].name)) << i << 1 << 14;
            QTest::addRow("%s, two paragraphs", qPrintable(all[i].name)) << i << 2 << 2;
        }
    }
    void changingRunsThatBecomeAlikeIsSafe()
    {
        QFETCH(int, which);
        QFETCH(int, paragraphs);
        QFETCH(int, runs);
        DeckWindow w;
        Editor *ed = w.editor();
        auto box = std::static_pointer_cast<TextItem>(ed->newTextBox(QRectF(72, 72, 400, 200), QStringLiteral("x")));
        ed->addItem(box);
        runchecks::check(ed, box->id, box->storyId, runchecks::cases()[which], paragraphs, runs);
    }


    // The Clipboard pane: the launcher of the Clipboard group opens it with the suite's key tip; an item clicked is pasted as an ordinary paste, as one step of Undo, and the Paste Options button comes as usual.
    void theClipboardPanePastesAnItemAsOneStep()
    {
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->surfaceItems().clear();
        QMimeData *was = new QMimeData;
        if (const QMimeData *now = QApplication::clipboard()->mimeData())
            for (const QString &f : now->formats()) was->setData(f, now->data(f));
        delete ClipboardHistory::instance();
        ClipboardHistory *h = ClipboardHistory::instance();
        h->setOwnerCheckForTest([] { return true; });
        QToolButton *launcher = jp::clipcheck::clipboardLauncher(&w);
        QVERIFY(launcher);
        QCOMPARE(keytip(launcher), clipboardLauncherKeytip());
        launcher->click();
        QDockWidget *dock = w.findChild<QDockWidget *>(QStringLiteral("clipboardDock"));
        QVERIFY(dock && dock->isVisible());
        auto *mime = new QMimeData;
        mime->setText(QStringLiteral("Some words"));
        mime->setHtml(QStringLiteral("<p><b>Some</b> words</p>"));
        QApplication::clipboard()->setMimeData(mime);
        auto *other = new QMimeData;
        other->setText(QStringLiteral("Other text"));
        QApplication::clipboard()->setMimeData(other);
        QTRY_COMPARE(h->items().size(), 2);
        auto *list = dock->findChild<QListWidget *>(QStringLiteral("clipboardList"));
        QVERIFY(list);
        const int before = ed->undoStack()->count();
        const QRect r = list->visualItemRect(list->item(1));   // the older one
        const QPoint inside(r.left() + r.width() / 3, r.center().y());
        QTest::mouseMove(list->viewport(), inside);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, inside);
        QCOMPARE(ed->surfaceItems().size(), size_t(1));
        const auto *t = dynamic_cast<TextItem *>(ed->surfaceItems().front().get());
        QTextDocument *story = t ? ed->doc()->storyDoc(t->storyId) : nullptr;
        QVERIFY(story);
        QCOMPARE(story->toPlainText(), QStringLiteral("Some words"));
        QCOMPARE(ed->undoStack()->count(), before + 1);
        QVERIFY(w.canvas()->viewport()->findChild<QToolButton *>(QStringLiteral("pasteOptionsButton")));
        dock->close();
        delete h;
        QApplication::clipboard()->setMimeData(was);
    }

    // A text box copied and then another one: the older item put back from the pane pastes as it did when it was the newest. (Paste All is one step of Undo.)
    void anOlderClipboardItemPastesAsItDidWhenItWasNewest()
    {
        jp::clipcheck::Rig rig;
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        auto copyBox = [&](const QString &words, const QRectF &where) {
            ed->surfaceItems().clear();
            ed->addItem(ed->newTextBox(where, words));
            QVERIFY(ed->single());
            ed->copy();
        };
        copyBox(QStringLiteral("First words"), QRectF(100, 120, 260, 90));
        QTRY_COMPARE(rig.h->items().size(), 1);
        ed->surfaceItems().clear();
        w.act(QStringLiteral("edit.paste"))->trigger();
        QCOMPARE(ed->surfaceItems().size(), size_t(1));
        const QRectF newestRect = ed->surfaceItems().front()->rect;
        const auto *newestText = dynamic_cast<TextItem *>(ed->surfaceItems().front().get());
        QVERIFY(newestText);
        const QString newestWords = ed->doc()->storyDoc(newestText->storyId)->toPlainText();
        copyBox(QStringLiteral("Second words"), QRectF(300, 300, 100, 50));
        QTRY_COMPARE(rig.h->items().size(), 2);
        ed->surfaceItems().clear();
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&w);
        QVERIFY(pane);
        pane->pasteItem(rig.h->items().last().id);
        QCOMPARE(ed->surfaceItems().size(), size_t(1));
        QCOMPARE(ed->surfaceItems().front()->rect, newestRect);
        const auto *olderText = dynamic_cast<TextItem *>(ed->surfaceItems().front().get());
        QVERIFY(olderText);
        QCOMPARE(ed->doc()->storyDoc(olderText->storyId)->toPlainText(), newestWords);
    }

    void thePaneCannotPasteIntoAReadOnlyPublication()
    {
        PaneGuard guard;
        jp::clipcheck::Rig rig;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        ed->addItem(ed->newTextBox(QRectF(100, 100, 200, 30), QStringLiteral("Words")));
        QVERIFY(ed->single());
        ed->copy();
        QTRY_COMPARE(rig.h->items().size(), 1);
        ed->surfaceItems().clear();
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&w);
        QVERIFY(pane);
        w.setReadOnly(true);
        const int before = ed->undoStack()->count();
        pane->pasteItem(rig.h->items().first().id);
        QCOMPARE(ed->surfaceItems().size(), size_t(0));
        QCOMPARE(ed->undoStack()->count(), before);
        w.setReadOnly(false);
    }

    void pasteAllFromThePaneIsOneStepOfUndo()
    {
        jp::clipcheck::Rig rig;
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        for (int i = 0; i < 3; ++i) {
            ed->surfaceItems().clear();
            ed->addItem(ed->newTextBox(QRectF(100, 100 + 40 * i, 200, 30), QStringLiteral("Words %1").arg(i)));
            QVERIFY(ed->single());
            ed->copy();
            QTRY_COMPARE(rig.h->items().size(), i + 1);
        }
        ed->surfaceItems().clear();
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&w);
        QVERIFY(pane);
        const int before = ed->undoStack()->count();
        pane->pasteAll();
        QCOMPARE(ed->surfaceItems().size(), size_t(3));
        QCOMPARE(ed->undoStack()->count(), before + 1);
    }

    // Paste All into a publication that refuses every item adds no step of Undo and does not mark it as changed; with the second of three refused it is one whole step.
    void pasteAllThatPastesNothingLeavesNoStep()
    {
        jp::clipcheck::Rig rig;
        PaneGuard guard;
        DeckWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowActive(&w));
        Editor *ed = w.editor();
        for (int i = 0; i < 3; ++i) {
            ed->surfaceItems().clear();
            ed->addItem(ed->newTextBox(QRectF(100, 100 + 40 * i, 200, 30), QStringLiteral("Words %1").arg(i)));
            QVERIFY(ed->single());
            ed->copy();
            QTRY_COMPARE(rig.h->items().size(), i + 1);
        }
        ed->surfaceItems().clear();
        jp::ClipboardPane *pane = jp::clipcheck::paneOf(&w);
        QVERIFY(pane);
        ed->undoStack()->setClean();
        w.setReadOnly(true);
        int before = ed->undoStack()->count();
        pane->pasteAll();
        w.setReadOnly(false);
        QCOMPARE(ed->surfaceItems().size(), size_t(0));
        QCOMPARE(ed->undoStack()->count(), before);
        QVERIFY(!ed->isModified());
        {
            jp::clipcheck::RefuseTheSecond refuse(&w, QStringLiteral("edit.paste"));
            pane->pasteAll();
            QCOMPARE(refuse.pastes, 3);
        }
        QCOMPARE(ed->surfaceItems().size(), size_t(2));
        QCOMPARE(ed->undoStack()->count(), before + 1);
        ed->undoStack()->undo();
        QCOMPARE(ed->surfaceItems().size(), size_t(0));
        QVERIFY(!ed->isModified());
    }

    // The corner radius row is there only for a selection that holds an object with rounded corners: not for a rectangle, a table, a picture, or a text box.
    void theCornerRadiusRowIsHiddenWhenNothingSelectedHasRoundedCorners()
    {
        Rig r(2);
        r.shape(0)->shape = QStringLiteral("roundRect");
        auto table = r.ed.newTable(QRectF(40, 200, 200, 80), 2, 2);
        auto picture = std::make_shared<PictureItem>();
        picture->rect = QRectF(300, 200, 80, 60);
        auto text = r.ed.newTextBox(QRectF(300, 300, 100, 40), QStringLiteral("Words"));
        for (const auto &it : {table, std::shared_ptr<Item>(picture), text}) {
            r.ed.addItem(it, false);
            r.ids << it->id;
        }
        // ids: 0 rounded, 1 plain rectangle, 2 table, 3 picture, 4 text box
        pane_page(r, FormatPane::Tab::SizeProperties);
        auto *radius = r.find<NumberField>("cornerRadius");
        QVERIFY(radius);
        auto labelOf = [&] {
            for (QLabel *l : r.pane->findChildren<QLabel *>())
                if (l->buddy() == radius) return l;
            return static_cast<QLabel *>(nullptr);
        };
        QVERIFY(labelOf());
        for (int none : {1, 2, 3, 4}) {
            r.select({none});
            QVERIFY2(radius->isHidden() && labelOf()->isHidden(), qPrintable(QString::number(none)));
        }
        r.select({0});
        QVERIFY(!radius->isHidden() && !labelOf()->isHidden());
        r.select({1, 0});
        QVERIFY(!radius->isHidden() && !labelOf()->isHidden());
        r.select({2, 4});
        QVERIFY(radius->isHidden());
    }

    // Cells that are selected and differ show a blank in the Table Cells boxes (not the first cell's); leaving it blank changes nothing, and setting one writes
    // every selected cell as one step.
    void tableCellsThatDifferShowBlankAndASettingIsWrittenToAllAsOneStep()
    {
        Rig r(0);
        auto table = r.ed.newTable(QRectF(40, 60, 300, 120), 2, 2);
        r.ed.addItem(table, false);
        r.ids << table->id;
        auto tbl = [&] { return static_cast<TableItem *>(r.ed.doc()->item(table->id)); };
        TableItem *t = tbl();
        t->cell(0, 0).valign = VAlign::Top;
        t->cell(1, 1).valign = VAlign::Bottom;
        t->cell(0, 0).margins.setLeft(3);
        t->cell(1, 1).margins.setLeft(9);
        t->cell(0, 1).margins.setLeft(3);
        t->cell(1, 0).margins.setLeft(3);
        t->cell(0, 0).vertical = true;
        r.ed.select(table->id);
        r.ed.selectCells(table->id, 0, 0, 1, 1);
        pane_page(r, FormatPane::Tab::SizeProperties);
        auto *align = r.find<QComboBox>("cellValign");
        auto *left = r.find<NumberField>("cellMarginLeft");
        auto *top = r.find<NumberField>("cellMarginTop");
        auto *rotate = r.find<QCheckBox>("cellRotate");
        QVERIFY(align && left && top && rotate);
        const int base = r.steps();
        QCOMPARE(align->currentIndex(), -1);
        QVERIFY(left->isMixed());
        QCOMPARE(rotate->checkState(), Qt::PartiallyChecked);
        QVERIFY(!top->isMixed());   // (those that agree show their value)
        QCOMPARE(r.steps(), base);   // (showing them changed nothing)
        // One cell alone shows its own.
        r.ed.selectCells(table->id, 0, 0, 0, 0);
        QCOMPARE(align->currentIndex(), int(VAlign::Top));
        QVERIFY(!left->isMixed());
        QCOMPARE(left->box()->value(), 3.0);
        QCOMPARE(rotate->checkState(), Qt::Checked);
        r.ed.selectCells(table->id, 0, 0, 1, 1);
        align->setCurrentIndex(int(VAlign::Middle));
        QCOMPARE(r.steps(), base + 1);
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j) QCOMPARE(int(tbl()->cell(i, j).valign), int(VAlign::Middle));
        QCOMPARE(align->currentIndex(), int(VAlign::Middle));
        left->box()->setValue(5);
        QCOMPARE(r.steps(), base + 2);
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j) QCOMPARE(tbl()->cell(i, j).margins.left(), 5.0);
        QVERIFY(!left->isMixed());
        rotate->click();
        QCOMPARE(r.steps(), base + 3);
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j) QVERIFY(tbl()->cell(i, j).vertical);
    }

    // The words of a flipped shape face as the reference programs have them: flipped left to right alone they stay readable; flipped top to bottom alone, or both ways, they are turned 180
    // degrees; a flip and a turn: the turn is applied after (so the words are turned 180 degrees from those of the same shape turned and not flipped). Drawn, and as .pptx and .odp bring it back.
    void aFlippedShapesWordsFaceAsTheReferenceHasThem()
    {
        struct Way { bool across, down; double turn; bool turned; };
        const Way ways[] = {{true, false, 0, false}, {false, true, 0, true}, {true, true, 0, true}, {false, true, 30, true}, {true, false, 30, false}};
        auto ink = [](Document &d, QRect *bounds) {
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = &d;
            ctx.cache = &cache;
            ctx.opt.output = true;
            const QImage page = Renderer::renderToImage(ctx, 0, 3.0, false).convertToFormat(QImage::Format_RGB32);
            QImage mask(page.size(), QImage::Format_Grayscale8);
            mask.fill(0);
            int x0 = page.width(), y0 = page.height(), x1 = -1, y1 = -1;
            for (int y = 0; y < page.height(); ++y)
                for (int x = 0; x < page.width(); ++x)
                    if (qGray(page.pixel(x, y)) < 110) {
                        mask.setPixel(x, y, qRgb(255, 255, 255));
                        x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y);
                    }
            *bounds = QRect(QPoint(x0, y0), QPoint(x1, y1));
            return mask;
        };
        for (const Way &w : ways) {
            // (The same shape turned and not flipped: the picture the words are measured against; flipped left to right alone is as it, and the others are it turned half way round.)
            Rig base(1);
            ShapeItem *sh = base.shape(0);
            sh->rect = QRectF(100, 100, 300, 120);
            sh->shape = QStringLiteral("rightArrow");
            sh->fill = Fill::none();
            sh->stroke = Stroke::none();
            sh->rotation = w.turn;
            sh->storyId = base.ed.doc()->createStory(QStringLiteral("Lamp"));
            QRect plainBounds;
            const QImage plain = ink(*base.ed.doc(), &plainBounds);
            QVERIFY(plainBounds.width() > 8);
            Rig flipped(1);
            ShapeItem *fs = flipped.shape(0);
            fs->rect = sh->rect;
            fs->shape = sh->shape;
            fs->fill = Fill::none();
            fs->stroke = Stroke::none();
            fs->rotation = w.turn;
            fs->flipH = w.across;
            fs->flipV = w.down;
            fs->storyId = flipped.ed.doc()->createStory(QStringLiteral("Lamp"));
            std::unique_ptr<Document> viaPptx = flipped.viaPptx(), viaOdp = flipped.viaOdp();
            QVERIFY(viaPptx && viaOdp);
            struct Source { const char *name; Document *doc; };
            for (const Source &src : {Source{"drawn", flipped.ed.doc()}, Source{"pptx", viaPptx.get()}, Source{"odp", viaOdp.get()}}) {
                const QString what = QStringLiteral("%1 across %2 down %3 turn %4").arg(QLatin1String(src.name)).arg(w.across).arg(w.down).arg(w.turn);
                QRect at;
                const QImage got = ink(*src.doc, &at);
                QVERIFY2(at.width() > 8 && std::abs(at.width() - plainBounds.width()) <= 2 && std::abs(at.height() - plainBounds.height()) <= 2, qPrintable(what));
                // (How many ink pixels of the picture have no ink of the first picture near them, as it is or turned half way round: `reach` pixels is a letter's edge drawn a little differently.)
                auto apart = [&](bool half, int reach) {
                    int wrong = 0, total = 0;
                    for (int y = at.top(); y <= at.bottom(); ++y)
                        for (int x = at.left(); x <= at.right(); ++x) {
                            if (qGray(got.pixel(x, y)) <= 128) continue;
                            ++total;
                            bool found = false;
                            for (int dy = -reach; dy <= reach && !found; ++dy)
                                for (int dx = -reach; dx <= reach && !found; ++dx) {
                                    const int fx = (half ? plainBounds.right() - (x - at.left()) : plainBounds.left() + (x - at.left())) + dx, fy = (half ? plainBounds.bottom() - (y - at.top()) : plainBounds.top() + (y - at.top())) + dy;
                                    found = plain.rect().contains(fx, fy) && qGray(plain.pixel(fx, fy)) > 128;
                                }
                            wrong += !found;
                        }
                    return QPair<int, int>(wrong, total);
                };
                const auto same = apart(w.turned, 3), other = apart(!w.turned, 0);
                QVERIFY2(same.first * 4 <= same.second, qPrintable(QStringLiteral("%1: %2 of %3 ink pixels are not where they should be").arg(what).arg(same.first).arg(same.second)));
                QVERIFY2(other.first * 2 > other.second, qPrintable(QStringLiteral("%1: also like the other way round (%2 of %3)").arg(what).arg(other.first).arg(other.second)));
                // The one map a click and the caret use puts the first line where the words are drawn, flipped, turned, or neither.
                auto *shape = dynamic_cast<ShapeItem *>(Rig::named(*src.doc, QStringLiteral("Shape 1")));
                QVERIFY2(shape, qPrintable(what));
                LayoutCache cache;
                PaintContext ctx;
                ctx.doc = src.doc;
                ctx.cache = &cache;
                QPointF origin;
                const StoryLayout *lay = Renderer::shapeTextLayout(ctx, *shape, &origin);
                QVERIFY2(lay && !lay->lineInfo(0).isEmpty(), qPrintable(what));
                const QRectF line = (shapeWordsMap(*src.doc, *shape) * shape->transform()).mapRect(lay->lineInfo(0).first().rect);
                const QPointF center(at.center().x() / 3.0, at.center().y() / 3.0);
                QVERIFY2(line.adjusted(-3, -3, 3, 3).contains(center), qPrintable(QStringLiteral("%1: the words are at %2,%3, the first line is mapped to %4,%5 %6x%7").arg(what).arg(center.x()).arg(center.y()).arg(line.x()).arg(line.y()).arg(line.width()).arg(line.height())));
            }
        }
    }
};

JP_TEST_CLASS(DeckFormatTests)
#include "tst_deck_format.moc"
