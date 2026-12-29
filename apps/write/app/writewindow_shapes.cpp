// JeffWrite's drawn objects: Insert > Shapes, Text Box, and Chart, the Shape Format and Chart Format tabs, the adjustments of the Picture Format tab, and Insert > Equation (the work on the document is
// core/pictureops.h and core/equationops.h).

#include "app/chartfromfile.h"
#include "app/clipboardpicture.h"
#include "app/writewindow.h"
#include "app/plaintext.h"
#include "app/chartedit.h"

#include "app/icons.h"
#include <QScrollBar>
#include "app/pageview.h"
#include "app/shapetools.h"
#include "app/bodyoptionsdialog.h"
#include <algorithm>
#include "app/uistyle.h"
#include "app/ribbon.h"
#include "app/filedialogs.h"
#include "app/ribbonbuilder.h"
#include "app/settings.h"
#include "app/picturetools.h"
#include "app/shapestyletools.h"
#include "core/blipeffects.h"
#include "core/picturefx.h"
#include "app/widgets.h"
#include "core/equationops.h"
#include "app/equationdialog.h"
#include "app/equationtab.h"
#include "core/pictureops.h"
#include "core/textboxops.h"
#include "office/drawingml.h"
#include "office/drawingml_geometry.h"
#include "render/shapes.h"
#include "app/compresspictures.h"
#include "render/textart.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QStandardPaths>
#include <QStatusBar>
#include <QLabel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QTableWidget>
#include <QPlainTextEdit>
#include <QVBoxLayout>

namespace jp {

namespace {

// The icon of a shape of the gallery: the shape library's own where it has one, else the paths of the preset's outline.
QIcon presetIcon(const QString &preset)
{
    if (preset == QLatin1String("line")) return icon(QStringLiteral("minus"));
    if (preset == QLatin1String("straightConnector1")) return icon(QStringLiteral("move-right"));
    const QString library = office::shapeForPreset(preset);
    if (!library.isEmpty() && !office::prefersPresetGeometry(preset)) return shapeIcon(library);
    const QSizeF size(18, 18);
    const office::Geometry geometry = office::presetGeometry(preset, {}, size);
    QPixmap pm(24, 24);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(3, 3);
    p.setPen(QPen(QColor(0x50, 0x50, 0x50), 1.2));
    p.setBrush(QColor(0xDD, 0xE6, 0xF2));
    for (const office::GeometryPath &g : geometry.paths) p.drawPath(g.path);
    return QIcon(pm);
}

// The name a shape has in the gallery's tip: the shape library's name where it has one, else the preset's name with its words apart.
QString presetTitle(const QString &preset)
{
    if (preset == QLatin1String("line")) return QCoreApplication::translate("jp::WriteWindow", "Line");
    if (preset == QLatin1String("straightConnector1")) return QCoreApplication::translate("jp::WriteWindow", "Arrow");
    if (preset == QLatin1String("bentConnector3")) return QCoreApplication::translate("jp::WriteWindow", "Elbow Arrow");
    if (preset == QLatin1String("curvedConnector3")) return QCoreApplication::translate("jp::WriteWindow", "Curved Arrow");
    const QString library = office::shapeForPreset(preset);
    if (!library.isEmpty())
        if (const ShapeDef *def = shapeDef(library)) return def->name;
    QString out;
    for (const QChar ch : preset) {
        if (ch.isUpper() && !out.isEmpty()) out += QLatin1Char(' ');
        out += out.isEmpty() ? ch.toUpper() : ch;
    }
    return out;
}

QString groupTitle(const QString &name)
{
    static const char *const names[] = {QT_TRANSLATE_NOOP("jp::WriteWindow", "Lines"), QT_TRANSLATE_NOOP("jp::WriteWindow", "Rectangles"), QT_TRANSLATE_NOOP("jp::WriteWindow", "Basic Shapes"),
                                        QT_TRANSLATE_NOOP("jp::WriteWindow", "Block Arrows"), QT_TRANSLATE_NOOP("jp::WriteWindow", "Equation Shapes"),
                                        QT_TRANSLATE_NOOP("jp::WriteWindow", "Flowchart"), QT_TRANSLATE_NOOP("jp::WriteWindow", "Stars and Banners"),
                                        QT_TRANSLATE_NOOP("jp::WriteWindow", "Callouts")};
    for (const char *n : names)
        if (name == QLatin1String(n)) return QCoreApplication::translate("jp::WriteWindow", n);
    return name;
}

QVector<GalleryItem> shapeItems(bool replaceable)
{
    QVector<GalleryItem> v;
    for (const write::ShapeGroup &g : write::shapeGallery()) {
        if (replaceable && g.name == QLatin1String("Lines")) continue;
        for (const QString &preset : g.presets) v << GalleryItem{preset, presetTitle(preset), presetIcon(preset), groupTitle(g.name)};
    }
    return v;
}

// The Text Art gallery: "Aa" drawn in each style.
QVector<GalleryItem> textArtItems()
{
    QVector<GalleryItem> v;
    for (const TextArtStyle &st : textArtStyles()) {
        const QString sid = st.id;
        v << GalleryItem{sid, QCoreApplication::translate("Render", st.name.toUtf8().constData()), drawnIcon([sid](QPainter *p, const QRectF &rc) {
            TextArtItem w;
            for (const TextArtStyle &s : textArtStyles())
                if (s.id == sid) applyTextArtStyle(w, s);
            w.text = QStringLiteral("Aa");
            w.rect = QRectF(QPointF(0, 0), rc.size() * 0.8);
            const QPainterPath path = textArtPath(w, w.rect.size()).translated(rc.topLeft() + QPointF(rc.width() * 0.1, rc.height() * 0.1));
            p->fillPath(path, w.fill.brush(path.boundingRect(), ColorScheme()));
            if (!w.stroke.isNone()) p->strokePath(path, QPen(w.stroke.color.resolve(ColorScheme()), std::max(0.5, w.stroke.width / 2)));
        }), QString()};
    }
    return v;
}

const double kWeights[] = {0.25, 0.5, 0.75, 1, 1.5, 2.25, 3, 4.5, 6};
const int kTransparencies[] = {0, 25, 50, 75};   // percent: the presets of Shape Fill > Transparency
// The cap, join, and compound type of an outline, in the order and words of the shared line editor.
struct LineChoice {
    const char *id, *text;
    Qt::PenCapStyle cap;
    Qt::PenJoinStyle join;
};
const LineChoice kCaps[] = {{"flat", QT_TRANSLATE_NOOP("jp::LineEditor", "Flat"), Qt::FlatCap, Qt::MiterJoin}, {"round", QT_TRANSLATE_NOOP("jp::LineEditor", "Round"), Qt::RoundCap, Qt::MiterJoin},
                            {"square", QT_TRANSLATE_NOOP("jp::LineEditor", "Square"), Qt::SquareCap, Qt::MiterJoin}};
const LineChoice kJoins[] = {{"round", QT_TRANSLATE_NOOP("jp::LineEditor", "Round"), Qt::FlatCap, Qt::RoundJoin}, {"bevel", QT_TRANSLATE_NOOP("jp::LineEditor", "Bevel"), Qt::FlatCap, Qt::BevelJoin},
                             {"miter", QT_TRANSLATE_NOOP("jp::LineEditor", "Miter"), Qt::FlatCap, Qt::MiterJoin}};
const char *const kCompounds[] = {QT_TRANSLATE_NOOP("jp::LineEditor", "Single"), QT_TRANSLATE_NOOP("jp::LineEditor", "Double"), QT_TRANSLATE_NOOP("jp::LineEditor", "Thick Thin"),
                                  QT_TRANSLATE_NOOP("jp::LineEditor", "Thin Thick"), QT_TRANSLATE_NOOP("jp::LineEditor", "Triple")};

QString hexOf(const ColorRef &c, const ColorScheme &scheme)
{
    return c.isNone() ? QString() : c.resolve(scheme).name(QColor::HexRgb).mid(1).toUpper();
}

} // namespace

void WriteWindow::createShapeActions()
{
    static const std::pair<const char *, const char *> names[] = {
        {"simple", QT_TRANSLATE_NOOP("jp::WriteWindow", "Simple Text Box")}, {"plain", QT_TRANSLATE_NOOP("jp::WriteWindow", "Plain Text Box")},
        {"sidebar", QT_TRANSLATE_NOOP("jp::WriteWindow", "Sidebar")},        {"quote", QT_TRANSLATE_NOOP("jp::WriteWindow", "Pull Quote")},
        {"band", QT_TRANSLATE_NOOP("jp::WriteWindow", "Banner")},            {"note", QT_TRANSLATE_NOOP("jp::WriteWindow", "Note")}};
    for (const write::TextBoxDesign &design : write::textBoxDesigns()) {
        QString text = design.name;
        for (const auto &n : names)
            if (design.id == QLatin1String(n.first)) text = QCoreApplication::translate("jp::WriteWindow", n.second);
        mk(QStringLiteral("insert.textBox.") + design.id, text, "text-cursor-input", QKeySequence(), [this, design] {
            if (m_doc) m_view->insertTextBoxObject(design);
            m_view->setFocus(Qt::OtherFocusReason);
        });
    }
    mk("insert.textBox.draw", tr("Draw Text Box"), "text-cursor-input", QKeySequence(), [this] {
        if (m_doc) m_view->beginShapeDraw(QStringLiteral("textbox"));
        m_view->setFocus(Qt::OtherFocusReason);
        statusBar()->showMessage(tr("Drag on the page to draw the text box; click to put in one of its usual size. Shift keeps it square, and Esc stops."), 8000);
    });
    {
        static const std::pair<const char *, write::TextDirection> directions[] = {{"horz", write::TextDirection::Horizontal}, {"r90", write::TextDirection::Rotate90}, {"r270", write::TextDirection::Rotate270}};
        const QString texts[] = {tr("Horizontal"), tr("Rotate all text 90°"), tr("Rotate all text 270°")};
        int i = 0;
        for (const auto &d : directions) {
            const write::TextDirection direction = d.second;
            mk(QStringLiteral("shape.direction.") + QLatin1String(d.first), texts[i++], "rotate-cw", QKeySequence(), [this, direction] {
                m_view->changeSelectedPicture([direction](write::WriteDoc &doc, int position) { return write::setTextBoxDirection(doc, position, direction); });
                m_view->setFocus(Qt::OtherFocusReason);
            }, true);
        }
    }
    mk("shape.textOptions", tr("Text Options…"), "sliders-horizontal", QKeySequence(), [this] {
        const int at = m_view->selectedPicture();
        if (!m_doc || at < 0 || !write::textBoxTakesOptions(*m_doc, at)) return;
        office::TextBodyOptions options = write::textBoxOptions(*m_doc, at);
        const write::TextDirection was = write::textBoxDirection(*m_doc, at);
        options.direction = int(was);
        jp::TextOptionsAbilities can;
        if (!jp::textOptionsDialog(this, &options, can)) return;
        const write::TextDirection want = write::TextDirection(std::clamp(options.direction, 0, 2));
        // (one step of Undo for the body's choices and the direction together)
        m_view->changeSelectedPicture([options, want](write::WriteDoc &doc, int position) {
            QTextCursor group(doc.story());
            group.beginEditBlock();
            const bool body = write::setTextBoxOptions(doc, position, options);
            const bool turned = write::setTextBoxDirection(doc, position, want);
            group.endEditBlock();
            return body || turned;
        });
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("shape.editPoints", tr("Edit Points"), "spline", QKeySequence(), [this] {
        if (!m_doc) return;
        m_view->setEditPoints(act("shape.editPoints")->isChecked());
        if (act("shape.editPoints")->isChecked()) statusBar()->showMessage(tr("Drag a point to reshape. Ctrl+click a point to delete it, or the outline to add one. Press Esc when done."), 8000);
        m_view->setFocus(Qt::OtherFocusReason);
    }, true);
    {
        // Merge Shapes: the commands, words, and icons of the other programs (libs/page/app/shapetools.cpp).
        const pathops::Op ops[5] = {pathops::Op::Union, pathops::Op::Combine, pathops::Op::Subtract, pathops::Op::Intersect, pathops::Op::Fragment};
        const char *icons[5] = {"combine", "merge", "square-minus", "blend", "slice"};
        const QString names[5] = {QCoreApplication::translate("jp::ShapeTools", "Union"), QCoreApplication::translate("jp::ShapeTools", "Combine"), QCoreApplication::translate("jp::ShapeTools", "Subtract"),
                                  QCoreApplication::translate("jp::ShapeTools", "Intersect"), QCoreApplication::translate("jp::ShapeTools", "Fragment")};
        for (int i = 0; i < 5; ++i) {
            const pathops::Op op = ops[i];
            mk(QLatin1String(jp::kMergeShapeIds[i]), names[i], icons[i], QKeySequence(), [this, op] { mergeShapes(op); });
        }
        connect(m_view, &write::PageView::mergeBusy, this, [this](const QString &text, std::atomic<bool> *cancel) { jp::showMergeBox(this, text, cancel); });
        connect(m_view, &write::PageView::mergeBusyEnded, this, [this] { jp::closeMergeBox(this); });
    }
    mk("shape.editText", tr("Edit Text…"), "square-pen", QKeySequence(), [this] { editShapeText(); });
    mk("shape.createLink", tr("Create Link"), "link", QKeySequence(), [this] {
        if (!m_doc) return;
        m_view->beginTextBoxLink();
        if (m_view->linkingTextBoxes()) statusBar()->showMessage(tr("Click the empty text box that the words should go on in."), 8000);
    });
    mk("shape.breakLink", tr("Break Link"), "unlink", QKeySequence(), [this] {
        if (m_doc) m_view->breakTextBoxLink();
    });
    mk("shape.rotate.right", tr("Rotate Right 90°"), "rotate-cw", QKeySequence(), [this] { turnSelectedShape(90, true); });
    mk("shape.rotate.left", tr("Rotate Left 90°"), "rotate-ccw", QKeySequence(), [this] { turnSelectedShape(-90, true); });
    mk("arrange.flip.h", tr("Flip Horizontal"), "flip-horizontal-2", QKeySequence(), [this] {
        m_view->flipSelectedObjects(true);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("arrange.flip.v", tr("Flip Vertical"), "flip-vertical-2", QKeySequence(), [this] {
        m_view->flipSelectedObjects(false);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("shape.rotate.none", tr("No Rotation"), "refresh-ccw", QKeySequence(), [this] { turnSelectedShape(0, false); });
    struct Align {
        const char *id, *text, *icon;
        write::ObjectAlign align;
    };
    for (const Align &a : {Align{"left", QT_TRANSLATE_NOOP("jp::WriteWindow", "Align Left"), "align-start-vertical", write::ObjectAlign::Left},
                           Align{"center", QT_TRANSLATE_NOOP("jp::WriteWindow", "Align Center"), "align-center-vertical", write::ObjectAlign::Center},
                           Align{"right", QT_TRANSLATE_NOOP("jp::WriteWindow", "Align Right"), "align-end-vertical", write::ObjectAlign::Right},
                           Align{"top", QT_TRANSLATE_NOOP("jp::WriteWindow", "Align Top"), "align-start-horizontal", write::ObjectAlign::Top},
                           Align{"middle", QT_TRANSLATE_NOOP("jp::WriteWindow", "Align Middle"), "align-center-horizontal", write::ObjectAlign::Middle},
                           Align{"bottom", QT_TRANSLATE_NOOP("jp::WriteWindow", "Align Bottom"), "align-end-horizontal", write::ObjectAlign::Bottom}}) {
        const int which = int(a.align);
        mk(QStringLiteral("arrange.align.") + QLatin1String(a.id), QCoreApplication::translate("jp::WriteWindow", a.text), a.icon, QKeySequence(), [this, which] { alignSelectedObject(which); });
    }
    mk("arrange.alignToPage", tr("Align to Page"), "file", QKeySequence(), [] {}, true);
    mk("arrange.distribute.h", tr("Distribute Horizontally"), "align-horizontal-distribute-center", QKeySequence(), [this] {
        m_view->distributeSelectedObjects(true);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("arrange.distribute.v", tr("Distribute Vertically"), "align-vertical-distribute-center", QKeySequence(), [this] {
        m_view->distributeSelectedObjects(false);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    // The Shape Effects button of the Shape Format tab (it opens the menu; the command is here so that a ribbon or quick toolbar a person made can hold it).
    mk(QStringLiteral("shape.effects"), QCoreApplication::translate("jp::PictureTools", "Shape Effects"), "sparkles", QKeySequence(), [] {});
    for (const TextArtTransform &t : textArtTransforms()) {
        const QString id = t.id;
        mk(QStringLiteral("shape.textArt.warp.") + id, t.name, "waves", QKeySequence(), [this, id] {
            m_view->changeSelectedPicture([id](write::WriteDoc &d, int position) { return write::setTextArtWarp(d, position, id); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    mk("insert.drawingCanvas", tr("Drawing Canvas"), "frame", QKeySequence(), [this] {
        if (m_doc) m_view->insertDrawingCanvasObject();
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("shape.pictureFill", tr("Picture Fill…"), "image", QKeySequence(), [this] { fillSelectedShapeWithPicture(); });
    mk("view.selectionPane", tr("Selection Pane"), "layers", QKeySequence(), [this] { showSelectionPane(); });
    mk("arrange.group", tr("Group"), "group", QKeySequence(QStringLiteral("Ctrl+Alt+G")), [this] {
        m_view->groupSelectedObjects();
        m_view->setFocus(Qt::OtherFocusReason);
    });
    for (const auto &k : {std::pair<const char *, const char *>{"straight", "straightConnector1"}, {"elbow", "bentConnector3"}, {"curved", "curvedConnector3"}}) {
        const QString preset = QLatin1String(k.second);
        const QString text = QLatin1String(k.first) == QLatin1String("straight") ? tr("Straight Connector") : QLatin1String(k.first) == QLatin1String("elbow") ? tr("Elbow Connector") : tr("Curved Connector");
        mk(QStringLiteral("arrange.connect.") + QLatin1String(k.first), text, "route", QKeySequence(), [this, preset] {
            m_view->connectSelectedObjects(preset);
            m_view->setFocus(Qt::OtherFocusReason);
        });
    }
    mk("arrange.ungroup", tr("Ungroup"), "ungroup", QKeySequence(QStringLiteral("Ctrl+Alt+Shift+G")), [this] {
        m_view->ungroupSelectedObject();
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("arrange.regroup", tr("Regroup"), "group", QKeySequence(), [this] {
        m_view->regroupObjects();
        m_view->setFocus(Qt::OtherFocusReason);
    });
    struct Gradient {
        const char *id, *text;
        double angle;
        bool twoColors;
    };
    for (const Gradient &g : {Gradient{"down", QT_TRANSLATE_NOOP("jp::WriteWindow", "Linear Down"), 90, false}, Gradient{"up", QT_TRANSLATE_NOOP("jp::WriteWindow", "Linear Up"), 270, false},
                              Gradient{"right", QT_TRANSLATE_NOOP("jp::WriteWindow", "Linear Right"), 0, false}, Gradient{"left", QT_TRANSLATE_NOOP("jp::WriteWindow", "Linear Left"), 180, false},
                              Gradient{"diagonal", QT_TRANSLATE_NOOP("jp::WriteWindow", "Linear Diagonal"), 45, false}, Gradient{"sunset", QT_TRANSLATE_NOOP("jp::WriteWindow", "Sunset"), 90, true}}) {
        const double angle = g.angle;
        const bool two = g.twoColors;
        mk(QStringLiteral("shape.gradient.") + QLatin1String(g.id), QCoreApplication::translate("jp::WriteWindow", g.text), "blend", QKeySequence(), [this, angle, two] { gradientSelectedShape(angle, two); });
    }
    for (const double w : kWeights) {
        const double weight = w;
        mk(QStringLiteral("shape.weight.%1").arg(w), tr("%1 pt").arg(w), "minus", QKeySequence(), [this, weight] {
            const int at = m_view->selectedPictureForCommands();
            if (!m_doc || at < 0) return;
            const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
            // (A shape with no line gets one in the weight asked for, in the color it had or a dark gray.)
            const QString color = info.lineColor.isEmpty() ? QStringLiteral("404040") : info.lineColor;
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setShapeLine(d, position, color, weight, info.lineDash.isEmpty() ? QStringLiteral("solid") : info.lineDash); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    // Arrowheads of a line, an arrow, or a connector: the head end is its start and the tail end its end.
    struct Arrows {
        const char *id, *text;
        bool atStart, atEnd;
    };
    for (const Arrows &r : {Arrows{"none", QT_TRANSLATE_NOOP("jp::WriteWindow", "No Arrow"), false, false}, Arrows{"end", QT_TRANSLATE_NOOP("jp::WriteWindow", "Arrow at End"), false, true},
                            Arrows{"start", QT_TRANSLATE_NOOP("jp::WriteWindow", "Arrow at Start"), true, false}, Arrows{"both", QT_TRANSLATE_NOOP("jp::WriteWindow", "Arrows at Both Ends"), true, true}}) {
        const bool atStart = r.atStart, atEnd = r.atEnd;
        mk(QStringLiteral("shape.arrows.") + QLatin1String(r.id), QCoreApplication::translate("jp::WriteWindow", r.text), "move-right", QKeySequence(), [this, atStart, atEnd] {
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setShapeLineEnds(d, position, atStart, atEnd); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    for (const int percent : kTransparencies) {
        mk(QStringLiteral("shape.transparency.%1").arg(percent), tr("%1%").arg(percent), "blend", QKeySequence(), [this, percent] {
            m_view->changeSelectedPicture([percent](write::WriteDoc &d, int position) { return write::setShapeFillTransparency(d, position, percent / 100.0); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    // The outline's transparency, cap, join, and compound type: the choices and the words of the shared line editor (libs/shell), set on the shape's line.
    for (const int percent : kTransparencies) {
        mk(QStringLiteral("shape.lineTransparency.%1").arg(percent), tr("%1%").arg(percent), "blend", QKeySequence(), [this, percent] {
            m_view->changeSelectedPicture([percent](write::WriteDoc &d, int position) { return write::setShapeLineTransparency(d, position, percent / 100.0); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    for (const LineChoice &c : kCaps) {
        const Qt::PenCapStyle cap = c.cap;
        mk(QStringLiteral("shape.cap.") + QLatin1String(c.id), QCoreApplication::translate("jp::LineEditor", c.text), "minus", QKeySequence(), [this, cap] {
            m_view->changeSelectedPicture([cap](write::WriteDoc &d, int position) { return write::setShapeLineCap(d, position, cap); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    for (const LineChoice &c : kJoins) {
        const Qt::PenJoinStyle join = c.join;
        mk(QStringLiteral("shape.join.") + QLatin1String(c.id), QCoreApplication::translate("jp::LineEditor", c.text), "minus", QKeySequence(), [this, join] {
            m_view->changeSelectedPicture([join](write::WriteDoc &d, int position) { return write::setShapeLineJoin(d, position, join); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    for (int k = 0; k < 5; ++k) {
        mk(QStringLiteral("shape.compound.%1").arg(k), QCoreApplication::translate("jp::LineEditor", kCompounds[k]), "minus", QKeySequence(), [this, k] {
            m_view->changeSelectedPicture([k](write::WriteDoc &d, int position) { return write::setShapeLineCompound(d, position, k); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    struct Dash {
        const char *id, *text;
    };
    for (const Dash &d : {Dash{"solid", QT_TRANSLATE_NOOP("jp::WriteWindow", "Solid")}, Dash{"dot", QT_TRANSLATE_NOOP("jp::WriteWindow", "Round Dot")},
                          Dash{"sysDot", QT_TRANSLATE_NOOP("jp::WriteWindow", "Square Dot")}, Dash{"dash", QT_TRANSLATE_NOOP("jp::WriteWindow", "Dash")},
                          Dash{"dashDot", QT_TRANSLATE_NOOP("jp::WriteWindow", "Dash Dot")}, Dash{"lgDash", QT_TRANSLATE_NOOP("jp::WriteWindow", "Long Dash")}}) {
        const QString dash = QLatin1String(d.id);
        mk(QStringLiteral("shape.dash.") + dash, QCoreApplication::translate("jp::WriteWindow", d.text), "minus", QKeySequence(), [this, dash] {
            const int at = m_view->selectedPictureForCommands();
            if (!m_doc || at < 0) return;
            const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
            const QString color = info.lineColor.isEmpty() ? QStringLiteral("404040") : info.lineColor;
            const double weight = info.lineWeight > 0 ? info.lineWeight : 1.5;
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setShapeLine(d, position, color, weight, dash); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    // Format Shape and Format Picture (the object's menu, and the Format pane behind them).
    mk("object.format", tr("Format Shape…"), "paint-bucket", QKeySequence(), [this] { showFormatPane(true); });
}

namespace {

struct ChartName {
    write::ChartForm form;
    const char *id, *text, *icon;
};

const ChartName kChartNames[] = {
    {write::ChartForm::Column, "column", QT_TRANSLATE_NOOP("jp::WriteWindow", "Column"), "chart-column"},
    {write::ChartForm::ColumnStacked, "columnStacked", QT_TRANSLATE_NOOP("jp::WriteWindow", "Stacked Column"), "chart-column-stacked"},
    {write::ChartForm::ColumnPercent, "columnPercent", QT_TRANSLATE_NOOP("jp::WriteWindow", "100% Stacked Column"), "chart-column-stacked"},
    {write::ChartForm::Bar, "bar", QT_TRANSLATE_NOOP("jp::WriteWindow", "Bar"), "chart-bar"},
    {write::ChartForm::BarStacked, "barStacked", QT_TRANSLATE_NOOP("jp::WriteWindow", "Stacked Bar"), "chart-bar-stacked"},
    {write::ChartForm::Line, "line", QT_TRANSLATE_NOOP("jp::WriteWindow", "Line"), "chart-line"},
    {write::ChartForm::LineMarkers, "lineMarkers", QT_TRANSLATE_NOOP("jp::WriteWindow", "Line with Markers"), "chart-spline"},
    {write::ChartForm::Pie, "pie", QT_TRANSLATE_NOOP("jp::WriteWindow", "Pie"), "chart-pie"},
    {write::ChartForm::Doughnut, "doughnut", QT_TRANSLATE_NOOP("jp::WriteWindow", "Doughnut"), "chart-pie"},
    {write::ChartForm::Area, "area", QT_TRANSLATE_NOOP("jp::WriteWindow", "Area"), "chart-area"},
    {write::ChartForm::AreaStacked, "areaStacked", QT_TRANSLATE_NOOP("jp::WriteWindow", "Stacked Area"), "chart-area"},
    {write::ChartForm::Scatter, "scatter", QT_TRANSLATE_NOOP("jp::WriteWindow", "Scatter"), "chart-scatter"},
    {write::ChartForm::Radar, "radar", QT_TRANSLATE_NOOP("jp::WriteWindow", "Radar"), "radar"},
    {write::ChartForm::RadarMarkers, "radarMarkers", QT_TRANSLATE_NOOP("jp::WriteWindow", "Radar with Markers"), "radar"},
    {write::ChartForm::RadarFilled, "radarFilled", QT_TRANSLATE_NOOP("jp::WriteWindow", "Filled Radar"), "radar"},
    {write::ChartForm::StockHighLowClose, "stockHighLowClose", QT_TRANSLATE_NOOP("jp::WriteWindow", "High-Low-Close"), "chart-candlestick"},
    {write::ChartForm::StockOpenHighLowClose, "stockOpenHighLowClose", QT_TRANSLATE_NOOP("jp::WriteWindow", "Open-High-Low-Close"), "chart-candlestick"},
    {write::ChartForm::StockVolumeHighLowClose, "stockVolumeHighLowClose", QT_TRANSLATE_NOOP("jp::WriteWindow", "Volume-High-Low-Close"), "chart-candlestick"},
    {write::ChartForm::StockVolumeOpenHighLowClose, "stockVolumeOpenHighLowClose", QT_TRANSLATE_NOOP("jp::WriteWindow", "Volume-Open-High-Low-Close"), "chart-candlestick"},
    {write::ChartForm::Bubble, "bubble", QT_TRANSLATE_NOOP("jp::WriteWindow", "Bubble"), "circle-dot"},
    {write::ChartForm::Bubble3D, "bubble3D", QT_TRANSLATE_NOOP("jp::WriteWindow", "Bubble with 3-D Effect"), "circle-dot"},
};

} // namespace

void WriteWindow::createChartActions()
{
    for (const ChartName &n : kChartNames) {
        const write::ChartForm form = n.form;
        const QString text = QCoreApplication::translate("jp::WriteWindow", n.text);
        mk(QStringLiteral("insert.chart.") + QLatin1String(n.id), text, n.icon, QKeySequence(), [this, form] {
            if (m_doc) m_view->insertChartObject(form);
            m_view->setFocus(Qt::OtherFocusReason);
        });
        mk(QStringLiteral("chart.type.") + QLatin1String(n.id), text, n.icon, QKeySequence(), [this, form] {
            m_view->changeSelectedPicture([form](write::WriteDoc &d, int position) { return write::setChartForm(d, position, form); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    mk("insert.chart.fromFile", QCoreApplication::translate("jp::ChartActions", "From File…"), "folder-open", QKeySequence(), [this] {
        jp::ChartFile file;
        int index = 0;
        QString problem;
        if (m_doc && jp::askForChartFromFile(this, &file, &index) && !m_view->insertChartFromFile(file, index, &problem) && !problem.isEmpty()) jp::refuseChartFromFile(this, problem);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("chart.editData", tr("Edit Data…"), "table-2", QKeySequence(), [this] { editChartData(); });
    mk("chart.title", tr("Chart Title"), "type", QKeySequence(), [this] {
        const int at = m_view->selectedPicture();
        if (!m_doc || at < 0) return;
        const write::ChartInfo info = write::chartAt(*m_doc, at);
        const bool on = act("chart.title")->isChecked();
        const QString text = info.title;
        m_view->changeSelectedPicture([on, text](write::WriteDoc &d, int position) { return write::setChartTitle(d, position, on, text); });
        m_view->setFocus(Qt::OtherFocusReason);
    }, true);
    mk("chart.editTitle", tr("Edit Chart Title…"), "square-pen", QKeySequence(), [this] { editChartTitle(); });
    struct Legend {
        const char *id, *text, *position;
    };
    for (const Legend &l : {Legend{"none", QT_TRANSLATE_NOOP("jp::WriteWindow", "No Legend"), ""}, Legend{"right", QT_TRANSLATE_NOOP("jp::WriteWindow", "Legend at Right"), "r"},
                            Legend{"top", QT_TRANSLATE_NOOP("jp::WriteWindow", "Legend at Top"), "t"}, Legend{"left", QT_TRANSLATE_NOOP("jp::WriteWindow", "Legend at Left"), "l"},
                            Legend{"bottom", QT_TRANSLATE_NOOP("jp::WriteWindow", "Legend at Bottom"), "b"}}) {
        const QString position = QLatin1String(l.position);
        mk(QStringLiteral("chart.legend.") + QLatin1String(l.id), QCoreApplication::translate("jp::WriteWindow", l.text), "list-checks", QKeySequence(), [this, position] {
            m_view->changeSelectedPicture([position](write::WriteDoc &d, int at) { return write::setChartLegend(d, at, position); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    for (const bool values : {false, true}) {
        const QString which = values ? QStringLiteral("value") : QStringLiteral("category");
        const write::ChartAxisKind kind = values ? write::ChartAxisKind::Value : write::ChartAxisKind::Category;
        mk(QStringLiteral("chart.axis.") + which, values ? tr("Axis of Values") : tr("Axis of Categories"), "chart-line", QKeySequence(), [this, which, kind] {
            const bool on = act(QStringLiteral("chart.axis.") + which)->isChecked();
            m_view->changeSelectedPicture([on, kind](write::WriteDoc &d, int position) { return write::setChartAxis(d, position, kind, on); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
        mk(QStringLiteral("chart.axisTitle.") + which, values ? tr("Title of the Axis of Values…") : tr("Title of the Axis of Categories…"), "type", QKeySequence(), [this, values] { editChartAxisTitle(values); });
    }
    for (const char *id : {"valueMajor", "valueMinor", "categoryMajor"}) {
        const QString which = QLatin1String(id);
        const QString text = which == QLatin1String("valueMajor") ? tr("Major Gridlines of Values") : which == QLatin1String("valueMinor") ? tr("Minor Gridlines of Values") : tr("Major Gridlines of Categories");
        mk(QStringLiteral("chart.grid.") + which, text, "grid-2x2", QKeySequence(), [this, which] {
            const int at = m_view->selectedPicture();
            if (!m_doc || at < 0) return;
            const write::ChartInfo info = write::chartAt(*m_doc, at);
            const bool on = act(QStringLiteral("chart.grid.") + which)->isChecked();
            const bool categories = which == QLatin1String("categoryMajor"), minorOne = which == QLatin1String("valueMinor");
            const bool major = categories ? on : (minorOne ? info.valueGridlines : on), minor = categories ? false : (minorOne ? on : info.valueMinorGridlines && on);
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) {
                return write::setChartGridlines(d, position, categories ? write::ChartAxisKind::Category : write::ChartAxisKind::Value, major, minor);
            });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    for (int style = 1; style <= 8; ++style) {
        mk(QStringLiteral("chart.style.%1").arg(style), tr("Style %1").arg(style), "palette", QKeySequence(), [this, style] {
            m_view->changeSelectedPicture([style](write::WriteDoc &d, int position) { return write::setChartStyle(d, position, style); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    mk("chart.dataLabels", tr("Data Labels"), "text", QKeySequence(), [this] {
        const bool on = act("chart.dataLabels")->isChecked();
        m_view->changeSelectedPicture([on](write::WriteDoc &d, int position) { return write::setChartDataLabels(d, position, on); });
        m_view->setFocus(Qt::OtherFocusReason);
    }, true);
    // The Chart tab: the editor every program shares (app/chartdesign.h).
    m_chartDesign = new ChartDesign(this, this);
    auto design = [this](const char *id, const QString &text, const char *icon, const std::function<void()> &run) {
        mk(QString::fromLatin1(id), text, icon, QKeySequence(), [this, run] {
            run();
            m_view->setFocus(Qt::OtherFocusReason);
        });
    };
    design("chartdesign.editData", tr("Edit Data…"), "table-2", [this] { m_chartDesign->editData(); });
    design("chartdesign.selectData", tr("Chart Data…"), "table-properties", [this] { m_chartDesign->selectData(); });
    design("chartdesign.switch", tr("Swap Rows and Columns"), "arrow-left-right", [this] { m_chartDesign->switchRowsAndColumns(); });
    design("chartdesign.changeType", tr("Chart Kind…"), "chart-no-axes-combined", [this] { m_chartDesign->changeType(); });
    design("chartdesign.formatPart", tr("Format Chart Part…"), "paintbrush", [this] { m_chartDesign->formatPart(); });
    design("chartdesign.formatText", tr("Format Chart Text…"), "type", [this] { m_chartDesign->formatText(); });
    design("chartdesign.addSeries", tr("Add Series"), "plus", [this] { m_chartDesign->addSeries(); });
    design("chartdesign.removeSeries", tr("Remove Series…"), "minus", [this] { m_chartDesign->removeSeries(); });
    design("chartdesign.formatSelection", tr("Format Selection…"), "paintbrush", [this] { m_chartDesign->formatSelection(); });
    design("chartdesign.resetStyle", tr("Reset to Match Style"), "rotate-ccw", [this] { m_chartDesign->resetSelectionToStyle(); });
    design("chartdesign.axisH", tr("Format Horizontal Axis…"), "ruler", [this] { m_chartDesign->formatAxis(true); });
    design("chartdesign.axisV", tr("Format Vertical Axis…"), "ruler", [this] { m_chartDesign->formatAxis(false); });
    m_chartButtonsTimer.setSingleShot(true);
    m_chartButtonsTimer.setInterval(0);
    connect(&m_chartButtonsTimer, &QTimer::timeout, this, [this] { placeChartButtons(); });
    connect(m_view->verticalScrollBar(), &QScrollBar::valueChanged, &m_chartButtonsTimer, qOverload<>(&QTimer::start));
    connect(m_view->horizontalScrollBar(), &QScrollBar::valueChanged, &m_chartButtonsTimer, qOverload<>(&QTimer::start));
    connect(m_view, &write::PageView::zoomChanged, &m_chartButtonsTimer, qOverload<>(&QTimer::start));
}

bool WriteWindow::chartNow(office::Chart *out)
{
    const int at = m_doc ? m_view->selectedPicture() : -1;
    if (at < 0) return false;
    const write::PictureInfo pic = write::pictureAt(*m_doc, m_doc->story(), at);
    if (!pic.valid || pic.kind != write::DrawnKind::Chart || !pic.editable) return false;
    return write::readChartAt(*m_doc, at, out);
}

QString WriteWindow::chartId() { return m_doc ? QString::number(m_view->selectedPicture()) : QString(); }

QSizeF WriteWindow::chartSize()
{
    const write::PictureInfo pic = m_doc ? write::pictureAt(*m_doc, m_doc->story(), m_view->selectedPicture()) : write::PictureInfo();
    return pic.valid ? QSizeF(pic.width, pic.height) : jp::ChartDesignHost::chartSize();
}

office::Theme WriteWindow::chartTheme() { return m_doc ? write::chartThemeOf(*m_doc) : office::defaultTheme(); }

bool WriteWindow::changeChart(const QString &label, const std::function<void(office::Chart *)> &edit)
{
    return m_view->changeSelectedPicture([edit](write::WriteDoc &d, int position) { return write::changeChartAt(d, position, edit); });
}

void WriteWindow::chartNotice(const QString &title, const QString &text, bool warning)
{
    Q_UNUSED(title);
    Q_UNUSED(warning);
    statusBar()->showMessage(text, 8000);
}

QByteArray WriteWindow::chartWorkbook()
{
    const int at = m_doc ? m_view->selectedPicture() : -1;
    return at >= 0 ? write::chartWorkbookAt(*m_doc, at) : QByteArray();
}

bool WriteWindow::chartSheetSource(office::Chart *chart, QByteArray *workbook, bool *ours)
{
    const int at = m_doc ? m_view->selectedPicture() : -1;
    return at >= 0 && write::chartSheetSourceAt(*m_doc, at, chart, workbook, ours);
}

bool WriteWindow::changeChartSheet(const QString &label, const QByteArray &book, const std::function<bool(office::Chart &)> &putValues)
{
    Q_UNUSED(label);
    const bool done = m_view->changeSelectedPicture([&book, &putValues](write::WriteDoc &d, int position) { return write::setChartSheet(d, position, book, putValues); });
    m_view->setFocus(Qt::OtherFocusReason);
    return done;
}

bool WriteWindow::changeChartWorkbookData(const QString &label, const office::sheet::ChartData &data)
{
    Q_UNUSED(label);
    const bool done = m_view->changeSelectedPicture([data](write::WriteDoc &d, int position) { return write::setChartWorkbookData(d, position, data); });
    m_view->setFocus(Qt::OtherFocusReason);
    return done;
}

// The three buttons stand beside a chart that is selected and can be changed.
void WriteWindow::placeChartButtons()
{
    office::Chart chart;
    QRectF r;
    const int at = m_doc ? m_view->selectedPicture() : -1;
    if (at >= 0 && chartNow(&chart) && m_view->pictureRect(at, &r) && !r.isEmpty()) {
        if (!m_chartButtons) {
            m_chartButtons = new ChartButtons(m_chartDesign, m_view->viewport(), [this](const QString &name) { return icon(name); }, this);
            connect(m_chartButtons, &ChartButtons::released, &m_chartButtonsTimer, qOverload<>(&QTimer::start));
        }
        m_chartButtons->place(r.toAlignedRect());
    } else if (m_chartButtons) {
        m_chartButtons->hide();
    }
}

void WriteWindow::chartRibbonParts(RibbonParts &parts)
{
    parts.colors[QStringLiteral("chart")] = QColor(0x8A, 0x5A, 0xA8);
    parts.menus[QStringLiteral("insertChart")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const ChartName &n : kChartNames) m->addAction(act(QStringLiteral("insert.chart.") + QLatin1String(n.id)));
        m->addSeparator();
        m->addAction(act(QStringLiteral("insert.chart.fromFile")));
        return m;
    };
    parts.menus[QStringLiteral("chartType")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        auto *group = new QActionGroup(m);
        for (const ChartName &n : kChartNames) {
            QAction *a = act(QStringLiteral("chart.type.") + QLatin1String(n.id));
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
    parts.menus[QStringLiteral("chartAxes")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        m->addAction(act("chart.axis.category"));
        m->addAction(act("chart.axis.value"));
        m->addSeparator();
        m->addAction(act("chart.axisTitle.category"));
        m->addAction(act("chart.axisTitle.value"));
        return m;
    };
    parts.menus[QStringLiteral("chartGridlines")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"valueMajor", "valueMinor", "categoryMajor"}) m->addAction(act(QStringLiteral("chart.grid.") + QLatin1String(id)));
        return m;
    };
    parts.menus[QStringLiteral("chartStyles")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        auto *group = new QActionGroup(m);
        for (int style = 1; style <= 8; ++style) {
            QAction *a = act(QStringLiteral("chart.style.%1").arg(style));
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
    parts.menus[QStringLiteral("chartElements")] = [this](QWidget *owner) { return m_chartDesign->elementsMenu(owner); };
    parts.menus[QStringLiteral("chartLayouts")] = [this](QWidget *owner) { return m_chartDesign->layoutsMenu(owner); };
    parts.menus[QStringLiteral("chartColors")] = [this](QWidget *owner) { return m_chartDesign->colorsMenu(owner); };
    parts.menus[QStringLiteral("chartLooks")] = [this](QWidget *owner) { return m_chartDesign->stylesMenu(owner); };
    parts.widgets[QStringLiteral("chartPartBox")] = [this]() -> QWidget * { return m_chartDesign->partBox(nullptr); };
    parts.menus[QStringLiteral("chartLegend")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        auto *group = new QActionGroup(m);
        for (const char *id : {"none", "right", "top", "left", "bottom"}) {
            QAction *a = act(QStringLiteral("chart.legend.") + QLatin1String(id));
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
}

void WriteWindow::refreshChartUi()
{
    const bool body = m_doc && !m_view->inHeaderFooter() && !m_view->inNote();
    for (const ChartName &n : kChartNames) act(QStringLiteral("insert.chart.") + QLatin1String(n.id))->setEnabled(body);
    act(QStringLiteral("insert.chart.fromFile"))->setEnabled(body);
    const int at = m_doc ? m_view->selectedPicture() : -1;
    const write::PictureInfo pic = at >= 0 ? write::pictureAt(*m_doc, m_doc->story(), at) : write::PictureInfo();
    const bool isChart = pic.valid && pic.kind == write::DrawnKind::Chart;
    m_ribbon->setContextVisible(QStringLiteral("Chart"), isChart, false);
    const write::ChartInfo info = isChart ? write::chartAt(*m_doc, at) : write::ChartInfo();
    const bool editable = isChart && pic.editable && info.valid;
    for (QAction *a : m_actions)
        if (a->objectName().startsWith(QLatin1String("chart."))) a->setEnabled(editable);
    // (the commands for the numbers are off for a chart whose numbers are not its own, and the tooltip says why)
    const QString problem = editable && !info.dataEditable ? m_chartDesign->dataRefusal() : QString();
    for (const char *id : {"chart.editData", "chartdesign.editData", "chartdesign.selectData"}) {
        QAction *a = act(QString::fromLatin1(id));
        // (the numbers of a workbook kept with the chart are edited cell by cell: a row or column can't be added, taken away, or swapped)
        const bool rearranges = info.dataFromWorkbook && QLatin1String(id) == QLatin1String("chartdesign.selectData");
        // (Edit Data opens the workbook's sheet for a chart that has one it can show, whatever its cells hold)
        const bool inSheet = info.dataInSheet && (QLatin1String(id) == QLatin1String("chart.editData") || QLatin1String(id) == QLatin1String("chartdesign.editData"));
        a->setEnabled(editable && (info.dataEditable || inSheet) && !rearranges);
        a->setToolTip(plainToolTip(inSheet ? QString() : rearranges && editable ? ChartDesign::workbookShapeProblem() : problem));
    }
    m_chartDesign->refreshRowsActions(editable, [this](const QString &id) { return act(id); });
    for (const char *id : {"chartdesign.changeType", "chartdesign.formatPart", "chartdesign.formatText", "chartdesign.formatSelection", "chartdesign.resetStyle"}) act(QString::fromLatin1(id))->setEnabled(editable);
    m_chartDesign->refreshParts();
    act("chartdesign.axisH")->setEnabled(editable && info.hasAxes);
    act("chartdesign.axisV")->setEnabled(editable && info.hasAxes);
    m_chartButtonsTimer.start();
    act("chart.editTitle")->setEnabled(editable);
    act("chart.title")->setChecked(editable && info.titleShown);
    act("chart.dataLabels")->setChecked(editable && info.dataLabels);
    for (const char *id : {"axis.category", "axis.value", "axisTitle.category", "axisTitle.value", "grid.valueMajor", "grid.valueMinor", "grid.categoryMajor"}) act(QStringLiteral("chart.") + QLatin1String(id))->setEnabled(editable && info.hasAxes);
    act("chart.axis.category")->setChecked(editable && info.categoryAxisShown);
    act("chart.axis.value")->setChecked(editable && info.valueAxisShown);
    act("chart.grid.valueMajor")->setChecked(editable && info.valueGridlines);
    act("chart.grid.valueMinor")->setChecked(editable && info.valueMinorGridlines);
    act("chart.grid.categoryMajor")->setChecked(editable && info.categoryGridlines);
    for (int style = 1; style <= 8; ++style) act(QStringLiteral("chart.style.%1").arg(style))->setChecked(editable && info.style == style);
    for (const ChartName &n : kChartNames) act(QStringLiteral("chart.type.") + QLatin1String(n.id))->setChecked(editable && info.form == n.form);
    static const std::pair<const char *, const char *> legends[] = {{"right", "r"}, {"top", "t"}, {"left", "l"}, {"bottom", "b"}};
    act("chart.legend.none")->setChecked(editable && !info.legendShown);
    for (const auto &l : legends) act(QStringLiteral("chart.legend.") + QLatin1String(l.first))->setChecked(editable && info.legendShown && info.legendPosition == QLatin1String(l.second));
}

void WriteWindow::editChartAxisTitle(bool values)
{
    const int at = m_view->selectedPicture();
    if (!m_doc || at < 0) return;
    const write::ChartInfo info = write::chartAt(*m_doc, at);
    if (!info.valid || !info.hasAxes) return;
    QString text = values ? info.valueAxisTitle : info.categoryAxisTitle;
    if (!askChartAxisTitle(this, values, &text)) return;
    const write::ChartAxisKind kind = values ? write::ChartAxisKind::Value : write::ChartAxisKind::Category;
    m_view->changeSelectedPicture([text, kind](write::WriteDoc &d, int position) { return write::setChartAxisTitle(d, position, kind, text); });
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::editChartTitle()
{
    const int at = m_view->selectedPicture();
    if (!m_doc || at < 0) return;
    const write::ChartInfo info = write::chartAt(*m_doc, at);
    if (!info.valid) return;
    QString text = info.title;
    if (!askChartTitle(this, &text)) return;
    m_view->changeSelectedPicture([text](write::WriteDoc &d, int position) { return write::setChartTitle(d, position, true, text); });
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::editChartData()
{
    const int at = m_view->selectedPicture();
    if (!m_doc || at < 0) return;
    const write::ChartInfo info = write::chartAt(*m_doc, at);
    if (!info.valid) return;
    if (!info.dataEditable && !info.dataInSheet) {
        statusBar()->showMessage(m_chartDesign->dataRefusal(), 8000);
        return;
    }
    if (info.dataInSheet || info.dataFromWorkbook) {
        m_chartDesign->editData();   // (the cells of the workbook kept with the chart: the shared editor's grid)
        return;
    }
    write::ChartData data = info.data;
    QString notice;
    if (!askChartData(this, &data, &notice, false, chartGridReadOnlyReason(write::chartWorkbookAt(*m_doc, at)))) {
        if (!notice.isEmpty()) statusBar()->showMessage(notice, 8000);
        return;
    }
    m_view->changeSelectedPicture([data](write::WriteDoc &d, int position) { return write::setChartData(d, position, data); });
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::insertEquationDialog() { equationDialog(QString()); }

// The position of the equation that is selected by itself (-1 for none): the Equation tab is shown for it.
int WriteWindow::selectedEquation() const
{
    if (!m_doc || !m_view) return -1;
    const QTextCursor now = m_view->cursor();
    return now.selectionEnd() - now.selectionStart() == 1 && !write::equationMarkupAt(*m_doc, now.selectionStart()).isEmpty() ? now.selectionStart() : -1;
}

int WriteWindow::equationNearCaret(QByteArray *markup) const
{
    if (!m_doc || !m_view) return -1;
    const QTextCursor now = m_view->cursor();
    const int from = now.selectionStart(), to = now.selectionEnd();
    for (const int candidate : to - from == 1 ? QList<int>{from} : (to == from ? QList<int>{from, from - 1} : QList<int>{})) {
        const QByteArray found = candidate >= 0 ? write::equationMarkupAt(*m_doc, candidate) : QByteArray();
        if (found.isEmpty()) continue;
        if (markup) *markup = found;
        return candidate;
    }
    return -1;
}

// An equation selected by itself or next to the caret is changed (whatever markup it has: one no line says is written in UnicodeMath or LaTeX); any other place puts a new one in.
// `pick` is what a button of the Equation tab puts in the line ("" for none).
void WriteWindow::equationDialog(const QString &pick)
{
    if (!m_doc || refuseIfReadOnly()) return;
    int editAt = -1;
    QString editLine;
    QByteArray markup;
    editAt = equationNearCaret(&markup);
    if (editAt >= 0) editLine = write::equationAt(*m_doc, editAt);
    // (This program lays an equation out as a line, so it keeps no form of it: Professional and Linear are only what the dialog starts in.)
    EquationForm form = equationLinearSetting() ? EquationForm::Linear : EquationForm::Professional;
    const QByteArray before = markup;
    if (!askEquationMarkup(this, editAt >= 0 ? tr("Edit Equation") : tr("Insert Equation"), &editLine, &markup, &form, pick)) return;
    if (editAt >= 0) {
        if (!write::replaceEquationMarkup(*m_doc, editAt, markup) && markup != before) statusBar()->showMessage(tr("This equation can't be changed."), 6000);
        m_view->setFocus(Qt::OtherFocusReason);
        return;
    }
    QTextCursor c = m_view->cursor();
    if (write::insertEquationMarkup(*m_doc, c, markup)) m_view->showCursor(c);
    else statusBar()->showMessage(tr("An equation can't be put here."), 6000);
    m_view->setFocus(Qt::OtherFocusReason);
}

// The Equation tab (equationtab.h): shown while an equation is selected by itself. Its buttons open the equation's dialog with the structure or symbol put in.
void WriteWindow::createEquationTabActions()
{
    EquationTabHandlers h;
    h.edit = [this](const QString &pick) { equationDialog(pick); };
    h.setLinear = [this](bool linear) {
        setEquationLinearSetting(linear);
        refreshShapeUi();
    };
    h.setSyntax = [this](EquationSyntax s) {
        setEquationSyntaxSetting(s);
        refreshShapeUi();
    };
    jp::createEquationTabActions([this](const QString &id, const QString &text, const QString &iconName, const std::function<void()> &fn, bool checkable) { return mk(id, text, iconName, QKeySequence(), fn, checkable); }, h);
    onEquationChoicesChanged(this, [this] { refreshShapeUi(); });
}

void WriteWindow::createPictureAdjustActions()
{
    createChartActions();
    mk("insert.equation", tr("Equation…"), "square-pi", QKeySequence(QStringLiteral("Alt+=")), [this] { insertEquationDialog(); });
    createEquationTabActions();
    mk("equation.saveToGallery", tr("Save Selection to Equation Gallery…"), "package-plus", QKeySequence(), [this] {
        QByteArray markup;
        if (equationNearCaret(&markup) < 0) {
            statusBar()->showMessage(tr("Select an equation first."), 6000);
            return;
        }
        if (jp::saveOwnEquation(this, markup)) statusBar()->showMessage(tr("Saved to the equation gallery."), 5000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    for (int i = 0; i < write::equationGallery().size(); ++i)
        mk(QStringLiteral("insert.equation.design.%1").arg(i), write::equationGallery().at(i).name, "square-pi", QKeySequence(), [this, i] {
            if (!m_doc || refuseIfReadOnly()) return;
            QTextCursor c = m_view->cursor();
            if (write::insertEquation(*m_doc, c, write::equationGallery().at(i).linear)) m_view->showCursor(c);
            else statusBar()->showMessage(tr("An equation can't be put here."), 6000);
            m_view->setFocus(Qt::OtherFocusReason);
        });
    mk("picture.cropHandles", tr("Crop"), "crop", QKeySequence(), [this] {
        if (!m_view->setCropMode(true)) statusBar()->showMessage(tr("This picture can't be cropped with handles. Set a turned or flipped picture upright first, or use Crop by Percent."), 8000);
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("picture.crop", tr("Crop by Percent…"), "crop", QKeySequence(), [this] { cropSelectedPicture(); });
    mk("picture.reset", tr("Reset Picture"), "refresh-ccw", QKeySequence(), [this] {
        m_view->changeSelectedPicture([](write::WriteDoc &d, int position) { return write::resetPicture(d, position); });
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("picture.resetSize", tr("Reset Picture & Size"), "refresh-ccw", QKeySequence(), [this] {
        m_view->changeSelectedPicture([](write::WriteDoc &d, int position) { return write::resetPictureAndSize(d, position); });
        m_view->setFocus(Qt::OtherFocusReason);
    });
    mk("picture.change", tr("Change Picture…"), "replace", QKeySequence(), [this] { changeSelectedPicture(); });
    mk("picture.changeClipboard", tr("From Clipboard"), "clipboard-paste", QKeySequence(), [this] { changeSelectedPictureFromClipboard(); });
    jp::watchClipboard(this, [this] { refreshPictureUi(); });
    mk("picture.compress", tr("Compress Pictures…"), "minimize-2", QKeySequence(), [this] { compressPicturesDialog(); });
    static const int steps[] = {-40, -20, 20, 40};
    for (const int v : steps) {
        mk(QStringLiteral("picture.correct.brightness.%1").arg(v), v < 0 ? tr("Brightness: %1%").arg(v) : tr("Brightness: +%1%").arg(v), "sun", QKeySequence(), [this, v] {
            const int at = m_view->selectedPictureForCommands();
            if (!m_doc || at < 0) return;
            const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setPictureCorrections(d, position, v / 100.0, info.contrast); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
        mk(QStringLiteral("picture.correct.contrast.%1").arg(v), v < 0 ? tr("Contrast: %1%").arg(v) : tr("Contrast: +%1%").arg(v), "contrast", QKeySequence(), [this, v] {
            const int at = m_view->selectedPictureForCommands();
            if (!m_doc || at < 0) return;
            const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setPictureCorrections(d, position, info.brightness, v / 100.0); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    mk("picture.correct.none", tr("Brightness: 0% (Normal), Contrast: 0% (Normal)"), "circle-slash", QKeySequence(), [this] {
        m_view->changeSelectedPicture([](write::WriteDoc &d, int position) { return write::setPictureCorrections(d, position, 0, 0); });
        m_view->setFocus(Qt::OtherFocusReason);
    });
    struct Recolor {
        const char *id, *text;
        write::PictureRecolor recolor;
    };
    for (const Recolor &r : {Recolor{"none", QT_TRANSLATE_NOOP("jp::WriteWindow", "No Recolor"), write::PictureRecolor::None},
                             Recolor{"gray", QT_TRANSLATE_NOOP("jp::WriteWindow", "Grayscale"), write::PictureRecolor::Grayscale},
                             Recolor{"bw", QT_TRANSLATE_NOOP("jp::WriteWindow", "Black and White"), write::PictureRecolor::BlackAndWhite}}) {
        const write::PictureRecolor recolor = r.recolor;
        mk(QStringLiteral("picture.recolor.") + QLatin1String(r.id), QCoreApplication::translate("jp::WriteWindow", r.text), "palette", QKeySequence(), [this, recolor] {
            m_view->changeSelectedPicture([recolor](write::WriteDoc &d, int position) { return write::setPictureRecolor(d, position, recolor); });
            m_view->setFocus(Qt::OtherFocusReason);
        }, true);
    }
    // Sharpen and soften, and color temperature: the shared picture filters (libs/page/app/picturetools), the same names in every app.
    for (const PictureFxCommand &c : pictureSharpenCommands() + pictureTemperatureCommands()) {
        const auto apply = c.apply;
        mk(c.id, c.text, QString(), QKeySequence(), [this, apply] { changePictureFilters(apply); });
    }
    mk("picture.recolor.washout", tr("Washout"), "palette", QKeySequence(), [this] {
        m_view->changeSelectedPicture([](write::WriteDoc &d, int position) {
            const bool a = write::setPictureRecolor(d, position, write::PictureRecolor::None);
            const bool b = write::setPictureCorrections(d, position, 0.7, -0.7);
            return a || b;
        });
        m_view->setFocus(Qt::OtherFocusReason);
    });
}

void WriteWindow::changePictureFilters(const std::function<void(PictureItem &)> &change)
{
    const int at = m_view ? m_view->selectedPictureForCommands() : -1;
    if (!m_doc || at < 0 || refuseIfReadOnly()) return;
    PictureItem probe;
    probe.blipEffects = write::pictureAt(*m_doc, m_doc->pictureStory(), at).filters;
    change(probe);
    const QVector<BlipEffect> filters = blipFilters(probe.blipEffects);
    QString key;
    const QImage original = write::pictureOriginalAt(*m_doc, at, &key);
    if (original.isNull()) {
        statusBar()->showMessage(tr("This picture can't be changed this way."), 6000);
        return;
    }
    // (A filter that takes long is worked out first, beside the window, with a box that can cancel it; the picture is made from what was worked out.)
    if (blipEffectsChange(filters) && !workOutPictureFilters(this, {PictureFilterJob{original, filters, key}})) return;
    m_doc->pictureNotice.clear();
    if (!m_view->changeSelectedPicture([filters](write::WriteDoc &d, int position) { return write::setPictureFilters(d, position, filters); }) && !m_doc->pictureNotice.isEmpty())
        statusBar()->showMessage(m_doc->pictureNotice, 8000);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::cropSelectedPicture()
{
    const int at = m_view->selectedPictureForCommands();
    if (!m_doc || at < 0) return;
    const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
    QDialog dlg(this);
    dlg.setObjectName(QStringLiteral("cropDialog"));
    dlg.setWindowTitle(tr("Crop Picture"));
    auto *layout = new QVBoxLayout(&dlg);
    auto *label = new QLabel(tr("How much to cut off each edge, as a percent of the whole picture. A negative number leaves room around the picture."), &dlg);
    label->setWordWrap(true);
    layout->addWidget(label);
    auto *form = new QFormLayout();
    QDoubleSpinBox *edges[4];
    const double values[4] = {info.cropLeft, info.cropTop, info.cropRight, info.cropBottom};
    const QString names[4] = {tr("Left:"), tr("Top:"), tr("Right:"), tr("Bottom:")};
    const char *objectNames[4] = {"cropLeft", "cropTop", "cropRight", "cropBottom"};
    for (int i = 0; i < 4; ++i) {
        edges[i] = new QDoubleSpinBox(&dlg);
        edges[i]->setObjectName(QLatin1String(objectNames[i]));
        edges[i]->setRange(-100, 98);
        edges[i]->setDecimals(1);
        edges[i]->setSuffix(QStringLiteral("%"));
        edges[i]->setValue(std::round(values[i] * 1000.0) / 10.0);
        form->addRow(names[i], edges[i]);
    }
    layout->addLayout(form);
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);
    if (dlg.exec() != QDialog::Accepted) return;
    const double l = edges[0]->value() / 100, t = edges[1]->value() / 100, r = edges[2]->value() / 100, b = edges[3]->value() / 100;
    if (!m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setPictureCrop(d, position, l, t, r, b); }) && l + r > 0.98)
        statusBar()->showMessage(tr("That cuts off all of the picture."), 6000);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::changeSelectedPicture()
{
    const int at = m_view->selectedPictureForCommands();
    if (!m_doc || at < 0) return;
    QString path;
    if (m_pictureChooser) {
        path = m_pictureChooser();
    } else {
        const QString dir = Settings::get().value(QStringLiteral("dirs/pictures"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString();
        const QString filter = tr("Pictures (*.png *.jpg *.jpeg *.gif *.bmp *.tif *.tiff *.webp *.svg)") + QStringLiteral(";;") + tr("All Files (*)");
        const QStringList paths = askPicturePaths(this, tr("Change Picture"), dir, filter, false, nullptr);
        if (paths.isEmpty()) return;
        Settings::get().setValue(QStringLiteral("dirs/pictures"), QFileInfo(paths.first()).absolutePath());
        path = paths.first();
    }
    if (path.isEmpty()) return;
    QByteArray bytes;
    const write::PictureResult read = write::readPictureFile(path, &bytes);
    if (read != write::PictureResult::Ok) {
        statusBar()->showMessage(read == write::PictureResult::TooLarge ? tr("That picture is too large to put in a document.") : tr("%1 can't be opened as a picture.").arg(QFileInfo(path).fileName()), 8000);
        return;
    }
    m_doc->pictureNotice.clear();
    const bool changed = m_view->changeSelectedPicture([bytes](write::WriteDoc &d, int position) { return write::changePictureFile(d, position, bytes) == write::PictureResult::Ok; });
    if (!changed && m_doc->pictureNotice.isEmpty()) statusBar()->showMessage(tr("%1 can't be opened as a picture.").arg(QFileInfo(path).fileName()), 8000);
    m_view->setFocus(Qt::OtherFocusReason);
}

// Change Picture > From Clipboard: the picture on the clipboard takes the place of the selected one, as a file's does.
void WriteWindow::changeSelectedPictureFromClipboard()
{
    const int at = m_view->selectedPictureForCommands();
    if (!m_doc || at < 0) return;
    bool tooLarge = false;
    // (As a picture from a file is held to, with the message its route gives.)
    const QByteArray png = jp::clipboardPicturePng(&tooLarge, write::kMostPictureBytes);
    if (png.isEmpty()) {
        statusBar()->showMessage(tooLarge ? tr("That picture is too large to put in a document.") : tr("There is no picture on the clipboard."), 8000);
        return;
    }
    m_doc->pictureNotice.clear();
    write::PictureResult result = write::PictureResult::Refused;
    const bool changed = m_view->changeSelectedPicture([png, &result](write::WriteDoc &d, int position) { return (result = write::changePictureFile(d, position, png)) == write::PictureResult::Ok; });
    if (!changed && m_doc->pictureNotice.isEmpty())
        statusBar()->showMessage(result == write::PictureResult::TooLarge ? tr("That picture is too large to put in a document.") : tr("The picture on the clipboard can't be used here."), 8000);
    m_view->setFocus(Qt::OtherFocusReason);
}

// Picture Format > Compress Pictures: asks for the target, then makes the pictures smaller as one step; tells how much was saved.
void WriteWindow::compressPicturesDialog()
{
    if (!m_doc) return;
    CompressChoices choices;
    if (!askCompressPictures(this, tr("Apply to all pictures in the document"), &choices, tr("A picture with an effect, such as Blur, is made smaller together with the original picture kept under it."))) return;
    int left = 0;
    const qint64 saved = compressPictures(choices.ppi, choices.all, choices.deleteCropped, &left);
    tellCompressSaved(this, saved, choices.all && left > 0 ? tr("%n picture was left at its full size, because it is in a place that cannot be changed here or would not be smaller.", nullptr, left) : QString());
}

// The pictures of the document (or the selected ones) made smaller for `ppi` pixels to the inch, as one step that undoes; the bytes saved.
qint64 WriteWindow::compressPictures(double ppi, bool all, bool deleteCropped, int *left)
{
    if (!m_doc || refuseIfReadOnly()) return 0;
    QVector<int> at;
    if (!all) {
        if (!m_view->inHeaderFooter())
            for (const int p : m_view->selectedObjects())
                if (write::isPictureAt(m_doc->story(), p)) at << p;
        if (at.isEmpty() && m_view->selectedPictureForCommands() >= 0) at << m_view->selectedPictureForCommands();
    }
    qint64 saved = 0;
    m_view->changeObjects([&](write::WriteDoc &d) {
        saved = all ? write::compressAllPictures(d, ppi, deleteCropped, left) : write::compressPictures(d, ppi, at, deleteCropped);
        return saved > 0;
    });
    m_view->setFocus(Qt::OtherFocusReason);
    return saved;
}

// Shape Format > Picture Fill: a picture chosen from a file is stretched over the shape or text box.
void WriteWindow::fillSelectedShapeWithPicture()
{
    const int at = m_view->selectedPictureForCommands();
    if (!m_doc || at < 0) return;
    QString path;
    if (m_pictureChooser) {
        path = m_pictureChooser();
    } else {
        const QString dir = Settings::get().value(QStringLiteral("dirs/pictures"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString();
        const QString filter = tr("Pictures (*.png *.jpg *.jpeg *.gif *.bmp *.tif *.tiff *.webp *.svg)") + QStringLiteral(";;") + tr("All Files (*)");
        const QStringList paths = askPicturePaths(this, tr("Picture Fill"), dir, filter, false, nullptr);
        if (paths.isEmpty()) return;
        Settings::get().setValue(QStringLiteral("dirs/pictures"), QFileInfo(paths.first()).absolutePath());
        path = paths.first();
    }
    if (path.isEmpty()) return;
    QByteArray bytes;
    const write::PictureResult read = write::readPictureFile(path, &bytes);
    if (read != write::PictureResult::Ok) {
        statusBar()->showMessage(read == write::PictureResult::TooLarge ? tr("That picture is too large to put in a document.") : tr("%1 can't be opened as a picture.").arg(QFileInfo(path).fileName()), 8000);
        return;
    }
    m_doc->pictureNotice.clear();
    const bool changed = m_view->changeSelectedPicture([bytes](write::WriteDoc &d, int position) { return write::setShapePictureFill(d, position, bytes) == write::PictureResult::Ok; });
    if (!changed && m_doc->pictureNotice.isEmpty()) statusBar()->showMessage(tr("%1 can't be used as a fill.").arg(QFileInfo(path).fileName()), 8000);
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::shapeRibbonParts(RibbonParts &parts)
{
    chartRibbonParts(parts);
    parts.menus[QStringLiteral("pictureCorrections")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *kind : {"brightness", "contrast"}) {
            for (const int v : {-40, -20, 20, 40}) m->addAction(act(QStringLiteral("picture.correct.%1.%2").arg(QLatin1String(kind)).arg(v)));
            m->addSeparator();
        }
        m->addSeparator();
        for (const PictureFxCommand &c : pictureSharpenCommands()) m->addAction(act(c.id));
        m->addSeparator();
        m->addAction(act("picture.correct.none"));
        return m;
    };
    parts.menus[QStringLiteral("pictureColor")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        auto *group = new QActionGroup(m);
        for (const char *id : {"none", "gray", "bw"}) {
            QAction *a = act(QStringLiteral("picture.recolor.") + QLatin1String(id));
            group->addAction(a);
            m->addAction(a);
        }
        m->addAction(act("picture.recolor.washout"));
        m->addSeparator();
        for (const PictureFxCommand &c : pictureTemperatureCommands()) m->addAction(act(c.id));
        return m;
    };
    parts.widgets[QStringLiteral("artisticEffectsButton")] = [this]() -> QWidget * {
        return artisticEffectsButton(
            [this] {
                const int at = m_view ? m_view->selectedPictureForCommands() : -1;
                return m_doc && at >= 0 ? write::pictureOriginalAt(*m_doc, at, nullptr) : QImage();
            },
            [this](int style) {
                changePictureFilters([style](PictureItem &p) { p.setArtistic(style); });
            },
            QStringLiteral("artisticEffectsButton"));
    };
    parts.widgets[QStringLiteral("pictureStyles")] = [this]() -> QWidget * {
        auto *g = new Gallery(QSize(60, 46), 6);
        g->setObjectName(QStringLiteral("pictureStyles"));
        g->setTitle(tr("Picture Styles"));
        g->setItemsProvider([this] { return pictureStyleItems(m_doc ? m_doc->flow().env.colors : builtinColorSchemes().value(0)); });
        g->setDrawnWith([this] { return schemeKey(m_doc ? m_doc->flow().env.colors : builtinColorSchemes().value(0)); });
        connect(g, &Gallery::activated, this, [this](const QString &id) {
            const int i = id.toInt();
            if (i < 0 || i >= pictureStyleCount()) return;
            m_view->changeSelectedPicture([i](write::WriteDoc &d, int position) { return write::setPictureStyle(d, position, i); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return g;
    };
    parts.menus[QStringLiteral("pictureEffects")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        fillPictureEffectsMenu(m, [this](const QString &, const EffectChange &change) {
            m_view->changeSelectedPicture([change](write::WriteDoc &d, int position) { return write::setPictureEffects(d, position, change); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return m;
    };
    parts.widgets[QStringLiteral("pictureBorder")] = [this]() -> QWidget * {
        auto *b = new ColorButton(QStringLiteral("pencil-line"), tr("Picture Border"), true, tr("No Outline"));
        b->setCurrent(ColorRef::none());
        connect(b, &ColorButton::colorPicked, this, [this](const ColorRef &c) {
            const int at = m_view->selectedPicture();
            if (!m_doc || at < 0) return;
            const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->story(), at);
            const QString hex = hexOf(c, m_doc->flow().env.colors);
            const double weight = info.lineWeight > 0 ? info.lineWeight : 1.5;
            const QString dash = info.lineDash.isEmpty() ? QStringLiteral("solid") : info.lineDash;
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setShapeLine(d, position, hex, weight, dash); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return b;
    };
    parts.colors[QStringLiteral("shape")] = QColor(0x2F, 0x8F, 0x83);
    parts.menus[QStringLiteral("shapeWeight")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        auto *group = new QActionGroup(m);
        for (const double w : kWeights) {
            QAction *a = act(QStringLiteral("shape.weight.%1").arg(w));
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
    parts.menus[QStringLiteral("shapeDash")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        auto *group = new QActionGroup(m);
        for (const char *id : {"solid", "dot", "sysDot", "dash", "dashDot", "lgDash"}) {
            QAction *a = act(QStringLiteral("shape.dash.") + QLatin1String(id));
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
    parts.menus[QStringLiteral("shapeArrows")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        m->setToolTipsVisible(true);
        auto *group = new QActionGroup(m);
        for (const char *id : {"none", "end", "start", "both"}) {
            QAction *a = act(QStringLiteral("shape.arrows.") + QLatin1String(id));
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
    parts.menus[QStringLiteral("shapeTransparency")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        m->setToolTipsVisible(true);
        auto *group = new QActionGroup(m);
        for (const int percent : kTransparencies) {
            QAction *a = act(QStringLiteral("shape.transparency.%1").arg(percent));
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
    parts.menus[QStringLiteral("shapeOutlineMore")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        m->setToolTipsVisible(true);
        auto submenu = [&](const QString &title, const QStringList &ids) {
            QMenu *sub = m->addMenu(title);
            sub->setToolTipsVisible(true);
            auto *group = new QActionGroup(sub);
            for (const QString &id : ids) {
                QAction *a = act(id);
                group->addAction(a);
                sub->addAction(a);
            }
        };
        QStringList clear, caps, joins, compounds;
        for (const int percent : kTransparencies) clear << QStringLiteral("shape.lineTransparency.%1").arg(percent);
        for (const LineChoice &c : kCaps) caps << QStringLiteral("shape.cap.") + QLatin1String(c.id);
        for (const LineChoice &c : kJoins) joins << QStringLiteral("shape.join.") + QLatin1String(c.id);
        for (int k = 0; k < 5; ++k) compounds << QStringLiteral("shape.compound.%1").arg(k);
        submenu(QCoreApplication::translate("jp::LineEditor", "Transparency"), clear);
        submenu(QCoreApplication::translate("jp::LineEditor", "Cap type"), caps);
        submenu(QCoreApplication::translate("jp::LineEditor", "Join type"), joins);
        submenu(QCoreApplication::translate("jp::LineEditor", "Compound type"), compounds);
        return m;
    };
    parts.menus[QStringLiteral("equationGallery")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (int i = 0; i < write::equationGallery().size(); ++i) m->addAction(act(QStringLiteral("insert.equation.design.%1").arg(i)));
        jp::addOwnEquationsToMenu(m, act("equation.saveToGallery"), [this](const jp::OwnEquation &eq) {
            if (!m_doc || refuseIfReadOnly()) return;
            QTextCursor c = m_view->cursor();
            if (write::insertEquationMarkup(*m_doc, c, eq.markup)) m_view->showCursor(c);
            else statusBar()->showMessage(tr("An equation can't be put here."), 6000);
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return m;
    };
    addEquationTabMenus(parts, [this](const QString &id) { return act(id); }, [this](const QString &pick) { equationDialog(pick); });
    parts.menus[QStringLiteral("objectAlign")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"left", "center", "right"}) m->addAction(act(QStringLiteral("arrange.align.") + QLatin1String(id)));
        m->addSeparator();
        for (const char *id : {"top", "middle", "bottom"}) m->addAction(act(QStringLiteral("arrange.align.") + QLatin1String(id)));
        m->addSeparator();
        m->addAction(act("arrange.alignToPage"));
        m->addSeparator();
        m->addAction(act("arrange.distribute.h"));
        m->addAction(act("arrange.distribute.v"));
        return m;
    };
    parts.menus[QStringLiteral("connectShapes")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"straight", "elbow", "curved"}) m->addAction(act(QStringLiteral("arrange.connect.") + QLatin1String(id)));
        return m;
    };
    // Shape Effects: the menu every app with shapes has (libs/page/app/picturetools); each choice is one step on the selected shape or text box.
    parts.menus[QStringLiteral("shapeEffects")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        m->setObjectName(QStringLiteral("shapeEffectsMenu"));
        connect(m, &QMenu::aboutToShow, m, [this] { refreshShapeEffectsMenus(); });
        fillShapeEffectsMenu(m, true, [this](const QString &label, const EffectChange &change) {
            m_view->changeSelectedPicture([change, label](write::WriteDoc &d, int position) {
                const write::WriteDoc::StepName stepName(d, label);   // (the step reads "Shape Effects", as it does in the other apps)
                return write::setShapeEffects(d, position, change);
            });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return m;
    };
    parts.menus[QStringLiteral("shapeGradient")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"down", "up", "right", "left", "diagonal", "sunset"}) m->addAction(act(QStringLiteral("shape.gradient.") + QLatin1String(id)));
        return m;
    };
    parts.widgets[QStringLiteral("pictureCropShape")] = [this]() -> QWidget * {
        auto *b = new GalleryButton(icon("crop"), tr("Crop to Shape"), QSize(30, 30), 8, true);
        b->setToolTip(tr("Crop to Shape"));
        b->setItemsProvider([] { return shapeItems(true); });
        connect(b, &GalleryButton::activated, this, [this](const QString &preset) {
            m_view->changeSelectedPicture([preset](write::WriteDoc &d, int position) { return write::setPictureCropShape(d, position, preset); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return b;
    };
    parts.menus[QStringLiteral("textDirection")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"horz", "r90", "r270"}) m->addAction(act(QStringLiteral("shape.direction.") + QLatin1String(id)));
        return m;
    };
    parts.menus[QStringLiteral("shapeRotate")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        for (const char *id : {"right", "left"}) m->addAction(act(QStringLiteral("shape.rotate.") + QLatin1String(id)));
        m->addAction(act("arrange.flip.v"));
        m->addAction(act("arrange.flip.h"));
        m->addAction(act("shape.rotate.none"));
        return m;
    };
    parts.widgets[QStringLiteral("textArtButton")] = [this]() -> QWidget * {
        auto *b = new GalleryButton(icon("case-sensitive"), tr("Text Art"), QSize(30, 30), 6, true);
        b->setToolTip(tr("Text Art"));
        b->setItemsProvider([] { return textArtItems(); });
        connect(b, &GalleryButton::activated, this, [this](const QString &style) {
            if (m_doc) m_view->insertTextArtObject(style);
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return b;
    };
    parts.widgets[QStringLiteral("textArtStyles")] = [this]() -> QWidget * {
        auto *b = new GalleryButton(icon("case-sensitive"), tr("Text Art Styles"), QSize(30, 30), 6, true);
        b->setToolTip(tr("Text Art Styles"));
        b->setItemsProvider([] { return textArtItems(); });
        connect(b, &GalleryButton::activated, this, [this](const QString &style) {
            m_view->changeSelectedPicture([style](write::WriteDoc &d, int position) { return write::setTextArtStyle(d, position, style); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return b;
    };
    parts.menus[QStringLiteral("textArtWarp")] = [this](QWidget *owner) {
        auto *m = new QMenu(owner);
        auto *group = new QActionGroup(m);
        for (const TextArtTransform &t : textArtTransforms()) {
            QAction *a = act(QStringLiteral("shape.textArt.warp.") + t.id);
            group->addAction(a);
            m->addAction(a);
        }
        return m;
    };
    parts.widgets[QStringLiteral("shapesButton")] = [this]() -> QWidget * {
        auto *b = new GalleryButton(icon("shapes"), tr("Shapes"), QSize(30, 30), 8, true);
        b->setToolTip(tr("Shapes"));
        b->setItemsProvider([] { return shapeItems(false); });
        connect(b, &GalleryButton::activated, this, [this](const QString &preset) {
            if (m_doc) m_view->beginShapeDraw(preset);
            m_view->setFocus(Qt::OtherFocusReason);
            statusBar()->showMessage(tr("Drag on the page to draw the shape; click to put in one of its usual size. Shift keeps it in proportion, and Esc stops."), 8000);
        });
        return b;
    };
    parts.widgets[QStringLiteral("changeShape")] = [this]() -> QWidget * {
        auto *b = new GalleryButton(icon("shapes"), tr("Change Shape"), QSize(30, 30), 8, true);
        b->setToolTip(tr("Change Shape"));
        b->setItemsProvider([] { return shapeItems(true); });
        connect(b, &GalleryButton::activated, this, [this](const QString &preset) {
            m_view->changeSelectedPicture([preset](write::WriteDoc &d, int position) { return write::setShapePreset(d, position, preset); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return b;
    };
    parts.widgets[QStringLiteral("shapeStyles")] = [this]() -> QWidget * {
        return makeShapeStyleGallery([this] { return m_doc ? write::shapeLookColors(*m_doc) : builtinColorSchemes().value(0); }, [this](int row, int slot) {
            m_view->changePickedObjects([row, slot](write::WriteDoc &d, const QVector<int> &positions) { return write::setShapeStyles(d, positions, row, slot); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
    };
    parts.widgets[QStringLiteral("shapeFill")] = [this]() -> QWidget * {
        auto *b = new ColorButton(QStringLiteral("paint-bucket"), tr("Shape Fill"), true, tr("No Fill"));
        b->setObjectName(QStringLiteral("shapeFill"));
        b->setCurrent(ColorRef::none());
        connect(b, &ColorButton::colorPicked, this, [this](const ColorRef &c) {
            if (!m_doc) return;
            const QString hex = hexOf(c, m_doc->flow().env.colors);
            m_view->changeSelectedPicture([hex](write::WriteDoc &d, int position) { return write::setShapeFill(d, position, hex); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return b;
    };
    parts.widgets[QStringLiteral("shapeOutline")] = [this]() -> QWidget * {
        auto *b = new ColorButton(QStringLiteral("pencil-line"), tr("Shape Outline"), true, tr("No Outline"));
        b->setObjectName(QStringLiteral("shapeOutline"));
        b->setCurrent(ColorRef::none());
        connect(b, &ColorButton::colorPicked, this, [this](const ColorRef &c) {
            const int at = m_view->selectedPictureForCommands();
            if (!m_doc || at < 0) return;
            const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
            const QString hex = hexOf(c, m_doc->flow().env.colors);
            const double weight = info.lineWeight > 0 ? info.lineWeight : 1.5;
            const QString dash = info.lineDash.isEmpty() ? QStringLiteral("solid") : info.lineDash;
            m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setShapeLine(d, position, hex, weight, dash); });
            m_view->setFocus(Qt::OtherFocusReason);
        });
        return b;
    };
    for (int which = 0; which < 2; ++which) {
        parts.widgets[which == 0 ? QStringLiteral("shapeHeight") : QStringLiteral("shapeWidth")] = [this, which]() -> QWidget * {
            auto *spin = new MeasureSpin();
            spin->setObjectName(which == 0 ? QStringLiteral("shapeHeightField") : QStringLiteral("shapeWidthField"));
            spin->setAccessibleName(which == 0 ? tr("Shape height") : tr("Shape width"));
            m_shapeFields << spin;
            connect(spin, &QDoubleSpinBox::editingFinished, this, [this, spin, which] {
                const int at = m_view->selectedPictureForCommands();
                if (m_updatingFields || !m_doc || at < 0) return;
                const write::PictureInfo now = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
                if (!now.valid) return;
                double w = now.width, h = now.height;
                (which == 0 ? h : w) = spin->value();
                if (std::abs(w - now.width) < 0.005 && std::abs(h - now.height) < 0.005) return;
                m_view->changeSelectedPicture([w, h](write::WriteDoc &d, int position) { return write::setPictureSize(d, position, w, h); });
            });
            return spin;
        };
    }
}

void WriteWindow::mergeShapes(jp::pathops::Op op)
{
    if (!m_doc) return;
    // (The words of the shapes taken out go: ask once first.)
    if (m_view->mergeWordsLost() > 0) {
        jp::MessageBox box(QMessageBox::Question, QCoreApplication::translate("jp::ShapeTools", "Merge Shapes"),
                           tr("Some of the shapes have text. Merging removes the text of every shape but the first one you selected. Merge anyway?"), QMessageBox::NoButton, this);
        box.setObjectName(QStringLiteral("mergeTextBox"));
        box.setTextFormat(Qt::PlainText);
        box.addButton(QMessageBox::Cancel);
        QPushButton *go = box.addButton(QCoreApplication::translate("jp::ShapeTools", "Merge"), QMessageBox::AcceptRole);
        box.exec();
        if (box.clickedButton() != go) return;
    }
    QString why;
    int made = 0, lost = 0;
    const bool ok = m_view->mergeSelectedShapes(op, &why, &made, &lost);
    QString message = !ok ? why : made > 1 ? QCoreApplication::translate("jp::ShapeTools", "Made %n shapes.", "", made) : QString();
    if (ok && lost > 0) message += (message.isEmpty() ? QString() : QStringLiteral(" ")) + tr("The text of the other shapes was removed.");
    if (!message.isEmpty()) statusBar()->showMessage(message, 8000);
    m_view->setFocus(Qt::OtherFocusReason);
}

// The Shape Effects menus take a shape or a text box, not a group (a group is one object: its parts take no effects through it) or a locked one: for those the entries are shown off, not left
// on to do nothing.
void WriteWindow::refreshShapeEffectsMenus()
{
    const int at = m_doc ? m_view->selectedPictureForCommands() : -1;
    const write::PictureInfo info = at >= 0 ? write::pictureAt(*m_doc, m_doc->pictureStory(), at) : write::PictureInfo();
    const bool shape = info.valid && info.kind != write::DrawnKind::Picture && info.kind != write::DrawnKind::Chart && info.kind != write::DrawnKind::Diagram;
    const bool on = shape && info.editable && !(at >= 0 && !m_view->inHeaderFooter() && write::isGroupAt(*m_doc, at));
    for (QMenu *m : findChildren<QMenu *>(QStringLiteral("shapeEffectsMenu")))
        for (QAction *a : m->actions()) a->setEnabled(on);
}

void WriteWindow::refreshShapeUi()
{
    const bool body = m_doc && !m_view->inHeaderFooter() && !m_view->inNote();
    // (A text box goes in a header or a footer, in line with its words; the rest of these go in the text only.)
    const bool boxes = m_doc && !m_view->inNote();
    for (const write::TextBoxDesign &design : write::textBoxDesigns()) act(QStringLiteral("insert.textBox.") + design.id)->setEnabled(boxes);
    act("insert.textBox.draw")->setEnabled(boxes);
    act("insert.equation")->setEnabled(body);
    act("insert.drawingCanvas")->setEnabled(body);
    for (int i = 0; i < write::equationGallery().size(); ++i) act(QStringLiteral("insert.equation.design.%1").arg(i))->setEnabled(body);
    // (A shape in line with the words of a header or footer being edited has the commands that change the shape itself; those that read the text's own objects are for the text's.)
    const int at = m_doc ? m_view->selectedPictureForCommands() : -1;
    const int bodyAt = m_view->inHeaderFooter() ? -1 : at;
    const write::PictureInfo info = at >= 0 ? write::pictureAt(*m_doc, m_doc->pictureStory(), at) : write::PictureInfo();
    const bool shape = info.valid && info.kind != write::DrawnKind::Picture && info.kind != write::DrawnKind::Chart && info.kind != write::DrawnKind::Diagram;
    refreshChartUi();
    m_ribbon->setContextVisible(QStringLiteral("Shape Tools"), shape, false);
    m_ribbon->setContextVisible(QString::fromLatin1(kEquationContext), selectedEquation() >= 0, false);
    {
        // (on while the caret is in or beside an equation, as the Equation tab's own commands treat it; off, its tip says why)
        QAction *save = act("equation.saveToGallery");
        const bool near = equationNearCaret() >= 0;
        save->setEnabled(near);
        save->setToolTip(jp::plainToolTip(near ? jp::withoutMnemonic(save->text()) : tr("Select an equation first.")));
    }
    showEquationTabChoices([this](const QString &id) { return m_actions.value(id); }, equationLinearSetting(), equationSyntaxSetting());
    // (A group is one object: its parts take no fill, line, or words through it; it moves, sizes, orders, and is taken apart.)
    const bool group = info.valid && write::isGroupAt(*m_doc, bodyAt);
    const bool editable = shape && info.editable && !group;
    // (The picture kept beside a 3-D model takes only the box commands, which the Picture tools and the size fields give it: what changes the picture itself would part it from the model.)
    const bool drawn = info.valid && info.editable && info.kind != write::DrawnKind::Chart && info.kind != write::DrawnKind::Diagram && !group && !info.keptModel;
    // (The commands that change the picture itself are for one in a header or footer too.)
    const int pictureAt = m_doc ? m_view->selectedPictureForCommands() : -1;
    const write::PictureInfo pic = pictureAt >= 0 ? write::pictureAt(*m_doc, m_doc->pictureStory(), pictureAt) : write::PictureInfo();
    const bool picture = pic.valid && pic.kind == write::DrawnKind::Picture && pic.editable && !pic.keptModel;
    refreshShapeEffectsMenus();
    for (QAction *a : m_actions) {
        const QString name = a->objectName();
        if (name.startsWith(QLatin1String("shape."))) a->setEnabled(editable);
        // (A picture takes a border: the line commands are for it too.)
        if (name.startsWith(QLatin1String("shape.weight.")) || name.startsWith(QLatin1String("shape.dash."))) a->setEnabled(drawn && info.kind != write::DrawnKind::Chart);
        if (name.startsWith(QLatin1String("shape.rotate."))) a->setEnabled(drawn && at >= 0 && info.kind != write::DrawnKind::Chart && !isReadOnly());
        if (name.startsWith(QLatin1String("arrange."))) a->setEnabled(drawn && bodyAt >= 0);   // (a shape in a header has no place on the page to be arranged at)
        if (name == QLatin1String("picture.crop") || name == QLatin1String("picture.cropHandles") || name == QLatin1String("picture.reset") || name == QLatin1String("picture.change") || name == QLatin1String("picture.compress") || name.startsWith(QLatin1String("picture.correct.")) ||
            name.startsWith(QLatin1String("picture.recolor.")) || name.startsWith(QLatin1String("picture.aspect.")) || name == QLatin1String("picture.fill") || name == QLatin1String("picture.fit"))
            a->setEnabled(picture && !(name == QLatin1String("picture.cropHandles") && pic.floating && m_view->inHeaderFooter()));   // (refreshPictureUi says why in its tip)
    }
    {
        // Merge Shapes needs two or more shapes or text boxes set at a place on one page (what the command would refuse stays off).
        const bool merges = m_doc && !isReadOnly() && m_view->canMergeSelectedShapes();
        for (const char *id : jp::kMergeShapeIds) act(QLatin1String(id))->setEnabled(merges);
    }
    if (picture) {
        for (const int v : {-40, -20, 20, 40}) {
            act(QStringLiteral("picture.correct.brightness.%1").arg(v))->setChecked(std::abs(pic.brightness - v / 100.0) < 0.01);
            act(QStringLiteral("picture.correct.contrast.%1").arg(v))->setChecked(std::abs(pic.contrast - v / 100.0) < 0.01);
        }
        // (There is nothing to take off a picture that is as it came.)
        const bool corrected = std::abs(pic.brightness) > 0.000005 || std::abs(pic.contrast) > 0.000005;
        act("picture.correct.none")->setEnabled(corrected);
        act("picture.reset")->setEnabled(corrected || pic.grayscale || pic.blackWhite || pic.lineWeight > 0 || std::abs(pic.cropLeft) + std::abs(pic.cropTop) + std::abs(pic.cropRight) + std::abs(pic.cropBottom) > 0.000005);
        act("picture.recolor.none")->setChecked(!pic.grayscale && !pic.blackWhite);
        act("picture.recolor.gray")->setChecked(pic.grayscale);
        act("picture.recolor.bw")->setChecked(pic.blackWhite);
    }
    {
        // Group needs two or more objects selected together that can join; Ungroup, a group that can be taken apart.
        const QVector<int> together = m_doc ? m_view->selectedObjects() : QVector<int>();
        bool canJoin = together.size() >= 2;
        for (const int p : together) canJoin = canJoin && write::canGroupObject(*m_doc, p);
        act("arrange.group")->setEnabled(canJoin);
        act("arrange.distribute.h")->setEnabled(together.size() >= 3);
        act("arrange.distribute.v")->setEnabled(together.size() >= 3);
        act("arrange.ungroup")->setEnabled(group && info.editable);
        act("arrange.regroup")->setEnabled(m_view->canRegroup() && !isReadOnly());
        // Flip works on any drawn object but a chart; a group is flipped by its parts, so a turned group, or one with a group inside it, is not. A document held read only is not changed.
        const bool flips = info.valid && info.editable && info.kind != write::DrawnKind::Chart && (!group || write::canGroupObject(*m_doc, at)) && !isReadOnly();
        act("arrange.flip.h")->setEnabled(flips);
        act("arrange.flip.v")->setEnabled(flips);
        // Connect needs exactly two objects, each a shape, text box, or picture that floats.
        bool canConnect = together.size() == 2;
        for (const int p : together) {
            const write::PictureInfo pi = write::pictureAt(*m_doc, m_doc->story(), p);
            canConnect = canConnect && pi.valid && pi.editable && pi.floating && pi.kind != write::DrawnKind::Line && pi.kind != write::DrawnKind::Chart && pi.kind != write::DrawnKind::Diagram;
        }
        for (const char *id : {"straight", "elbow", "curved"}) act(QStringLiteral("arrange.connect.") + QLatin1String(id))->setEnabled(canConnect);
    }
    {
        const std::optional<write::TextArtSpec> art = info.valid && info.editable && m_doc ? write::textArtAt(*m_doc, bodyAt) : std::nullopt;
        for (const TextArtTransform &t : textArtTransforms()) {
            QAction *a = act(QStringLiteral("shape.textArt.warp.") + t.id);
            a->setEnabled(art.has_value());
            a->setChecked(art && art->warp == t.id);
        }
    }
    {
        // (Edit Points says why it is not offered for a shape drawn in more than one part, a flipped one, or one with too many points.)
        // (A shape of a header or footer being edited has its points too: `at` is in the story the shape is in.)
        const QString problem = editable && m_doc ? write::editPointsProblem(*m_doc, at) : QString();
        act("shape.editPoints")->setEnabled(editable && m_doc && problem.isEmpty() && !write::shapePoints(*m_doc, at).isEmpty());
        act("shape.editPoints")->setToolTip(jp::plainToolTip(problem.isEmpty() ? tr("Edit Points") : problem));
    }
    if (!act("shape.editPoints")->isEnabled() || !m_view->editingShapePoints()) act("shape.editPoints")->setChecked(m_view->editingShapePoints());
    act("shape.editText")->setEnabled(editable && write::textBoxText(*m_doc, bodyAt).has_value());
    act("shape.textOptions")->setEnabled(editable && write::textBoxTakesOptions(*m_doc, bodyAt));
    {
        const write::TextDirection now = editable ? write::textBoxDirection(*m_doc, bodyAt) : write::TextDirection::Horizontal;
        const bool takesWords = editable && write::textBoxText(*m_doc, bodyAt).has_value();
        const std::pair<const char *, write::TextDirection> directions[] = {{"horz", write::TextDirection::Horizontal}, {"r90", write::TextDirection::Rotate90}, {"r270", write::TextDirection::Rotate270}};
        for (const auto &d : directions) {
            act(QStringLiteral("shape.direction.") + QLatin1String(d.first))->setEnabled(takesWords);
            act(QStringLiteral("shape.direction.") + QLatin1String(d.first))->setChecked(takesWords && now == d.second);
        }
    }
    act("shape.createLink")->setEnabled(info.valid && info.editable && info.kind == write::DrawnKind::TextBox && write::canLinkTextBoxFrom(*m_doc, bodyAt));
    act("shape.breakLink")->setEnabled(info.valid && info.editable && info.kind == write::DrawnKind::TextBox && write::hasLinkedTextBoxAfter(*m_doc, bodyAt));
    for (const double w : kWeights) act(QStringLiteral("shape.weight.%1").arg(w))->setChecked(drawn && std::abs(info.lineWeight - w) < 0.01);
    for (const char *id : {"solid", "dot", "sysDot", "dash", "dashDot", "lgDash"})
        act(QStringLiteral("shape.dash.") + QLatin1String(id))->setChecked(drawn && (info.lineDash.isEmpty() ? QLatin1String(id) == QLatin1String("solid") : info.lineDash == QLatin1String(id)));
    {
        // (Arrowheads are for a line, an arrow, or a connector; transparency for a shape whose fill is one color. What is not offered says why in its tip.)
        const bool lineShape = drawn && info.kind == write::DrawnKind::Line;
        const QString noEnds = lineShape ? QString() : tr("Arrowheads are for a line, an arrow, or a connector.");
        const bool noLine = lineShape && info.lineColor.isEmpty();
        const bool solid = editable && !info.fillColor.isEmpty() && !info.pictureFill && info.gradientFrom.isEmpty();
        const QString noClear = solid ? QString() : tr("Transparency is for a shape with a solid fill. A shape with no fill, or a gradient or picture fill, has none to set.");
        const struct { const char *id; bool on; } ends[] = {{"none", !info.arrowStart && !info.arrowEnd}, {"end", !info.arrowStart && info.arrowEnd}, {"start", info.arrowStart && !info.arrowEnd}, {"both", info.arrowStart && info.arrowEnd}};
        for (const auto &e : ends) {
            QAction *a = act(QStringLiteral("shape.arrows.") + QLatin1String(e.id));
            a->setEnabled(lineShape && !noLine);
            a->setToolTip(jp::plainToolTip(noEnds.isEmpty() && noLine ? tr("This line has no outline to put an arrowhead on.") : noEnds.isEmpty() ? jp::withoutMnemonic(a->text()) : noEnds));
            a->setChecked(lineShape && e.on);
        }
        {
            // (The outline's own settings are for a shape that has an outline.)
            const bool lined = drawn && !info.lineColor.isEmpty();
            const QString noOutline = tr("This shape has no outline.");
            auto show = [&](const QString &id, bool on) {
                QAction *a = act(id);
                a->setEnabled(lined);
                a->setToolTip(jp::plainToolTip(lined ? a->text() : noOutline));
                a->setChecked(lined && on);
            };
            for (const int percent : kTransparencies) show(QStringLiteral("shape.lineTransparency.%1").arg(percent), std::abs(info.lineTransparency * 100.0 - percent) < 0.5);
            for (const LineChoice &c : kCaps) show(QStringLiteral("shape.cap.") + QLatin1String(c.id), info.lineCap == c.cap);
            for (const LineChoice &c : kJoins) show(QStringLiteral("shape.join.") + QLatin1String(c.id), info.lineJoin == c.join);
            for (int k = 0; k < 5; ++k) show(QStringLiteral("shape.compound.%1").arg(k), info.lineCompound == k);
        }
        for (const int percent : kTransparencies) {
            QAction *a = act(QStringLiteral("shape.transparency.%1").arg(percent));
            a->setEnabled(solid);
            a->setToolTip(jp::plainToolTip(solid ? jp::withoutMnemonic(a->text()) : noClear));
            a->setChecked(solid && std::abs(info.fillTransparency * 100.0 - percent) < 0.5);
        }
    }
    m_updatingFields = true;
    if (info.valid && (shape || info.kind == write::DrawnKind::Chart || info.kind == write::DrawnKind::Diagram))
        for (int i = 0; i + 1 < m_shapeFields.size(); i += 2) {
            m_shapeFields[i]->setPoints(info.height);
            m_shapeFields[i + 1]->setPoints(info.width);
        }
    m_updatingFields = false;
    refreshFormatPane();
}

void WriteWindow::editShapeText()
{
    // (The words are typed in the shape itself.)
    if (m_doc) m_view->beginShapeTextEdit();
}

void WriteWindow::alignSelectedObject(int align)
{
    const bool toPage = act("arrange.alignToPage")->isChecked();
    m_view->changeSelectedPicture([align, toPage](write::WriteDoc &d, int position) { return write::alignObject(d, position, write::ObjectAlign(align), toPage); });
    m_view->setFocus(Qt::OtherFocusReason);
}

// Fills the selected shape with a gradient from a lighter to a darker shade of its fill (or of a blue it has none of), or from yellow to red.
void WriteWindow::gradientSelectedShape(double angle, bool twoColors)
{
    const int at = m_view->selectedPictureForCommands();
    if (!m_doc || at < 0) return;
    const write::PictureInfo info = write::pictureAt(*m_doc, m_doc->pictureStory(), at);
    QColor base(QLatin1Char('#') + (info.fillColor.isEmpty() ? QStringLiteral("3B78B8") : info.fillColor));
    QString from = base.lighter(150).name(QColor::HexRgb).mid(1).toUpper(), to = base.darker(140).name(QColor::HexRgb).mid(1).toUpper();
    if (twoColors) {
        from = QStringLiteral("F7D154");
        to = QStringLiteral("D2452D");
    }
    m_view->changeSelectedPicture([=](write::WriteDoc &d, int position) { return write::setShapeGradient(d, position, from, to, angle); });
    m_view->setFocus(Qt::OtherFocusReason);
}

void WriteWindow::turnSelectedShape(double degrees, bool relative)
{
    const int at = m_view->selectedPictureForCommands();
    if (!m_doc || at < 0) return;
    const double now = write::pictureAt(*m_doc, m_doc->pictureStory(), at).rotation;
    const double to = relative ? now + degrees : degrees;
    m_view->changeSelectedPicture([to](write::WriteDoc &d, int position) { return write::setShapeRotation(d, position, to); });
    m_view->setFocus(Qt::OtherFocusReason);
}

// The Selection Pane: the floating objects of the document by name, the one in front first (the shared pane, selectionpane.h). A row picks the object; its box hides or shows it (the file
// format's own hidden mark); its name is typed in place; the buttons and a drag move it through the layers. Each change is a step of Undo.
void WriteWindow::showSelectionPane()
{
    if (!m_doc) return;
    if (m_selectionPane) {
        m_paneStale = true;
        m_selectionPane->refresh();
        m_selectionPane->show();
        m_selectionPane->raise();
        return;
    }
    SelectionPane::Source src;
    // The list is read from the document once for each change of its content (a document of thousands of objects is not scanned for each row or each click); a pick only moves the mark.
    auto objects = [this]() -> const QVector<write::FloatingObject> & {
        if (m_paneStale || !m_doc) {
            m_paneObjects = m_doc ? write::floatingObjects(*m_doc) : QVector<write::FloatingObject>();
            m_paneStale = false;
        }
        return m_paneObjects;
    };
    m_paneStale = true;
    src.rows = [this, objects] {
        QVector<SelectionPane::Row> rows;
        const QVector<int> picked = m_view->selectedObjects();
        const QSet<int> pickedSet(picked.cbegin(), picked.cend());
        const QVector<write::FloatingObject> &list = objects();
        rows.reserve(list.size());
        for (int i = 0; i < list.size(); ++i) {
            const QString name = list[i].name.isEmpty() ? tr("Object %1").arg(list.size() - i) : list[i].name;
            rows.push_back({name, !list[i].hidden, pickedSet.contains(list[i].position)});
        }
        return rows;
    };
    src.pick = [this, objects](int row) {
        const QVector<write::FloatingObject> &list = objects();
        if (row >= 0 && row < list.size()) m_view->selectPicture(list[row].position);
    };
    src.rename = [this, objects](int row, const QString &name) {
        const QVector<write::FloatingObject> &list = objects();
        if (row < 0 || row >= list.size()) return;
        const int at = list[row].position;
        if (list[row].name.isEmpty() && (name.trimmed().isEmpty() || name == tr("Object %1").arg(list.size() - row))) return;
        m_view->changeObjects([&](write::WriteDoc &d) { return write::setObjectName(d, at, name); });
    };
    src.show = [this, objects](int row, bool shown) {
        const QVector<write::FloatingObject> &list = objects();
        if (row < 0 || row >= list.size()) return;
        const int at = list[row].position;
        m_view->changeObjects([&](write::WriteDoc &d) { return write::setObjectHidden(d, at, !shown); });
    };
    src.showAll = [this](bool shown) { m_view->changeObjects([&](write::WriteDoc &d) { return write::setAllObjectsHidden(d, !shown); }); };
    src.move = [this, objects](int from, int to) {
        const QVector<write::FloatingObject> &list = objects();
        if (from < 0 || from >= list.size()) return;
        const int at = list[from].position;
        m_view->changeObjects([&](write::WriteDoc &d) { return write::moveFloatingObject(d, at, to - from); });
    };
    auto *pane = new SelectionPane(this, src);
    m_selectionPane = pane;
    // A change of the content makes the list be read again (once, when the pane is next drawn); a caret that moves without another object being picked does nothing.
    connect(m_view, &write::PageView::contentChanged, pane, [this, pane] {
        m_paneStale = true;
        pane->requestRefresh();
    });
    connect(m_view, &write::PageView::caretChanged, pane, [this, pane] {
        const QVector<int> now = m_view->selectedObjects();
        if (now == m_paneSelection) return;
        m_paneSelection = now;
        pane->requestRefresh();
    });
    pane->show();
    pane->raise();
}

} // namespace jp
