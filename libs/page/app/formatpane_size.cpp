// The Size & Properties page of the Format pane: size, place, turn, and what a text box or shape does with its text; and the alt text of
// every object.
#include "core/textdirection.h"
#include "render/shapes.h"
#include "app/formatpane_p.h"
#include "app/paneframe.h"

#include <QFormLayout>
#include <QLabel>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <cmath>

namespace jp::format {

namespace {

using std::nullopt;

// The size a picture has before it is changed: its pixels at 96 to the inch.
QSizeF nativeSize(FormatPane *pane, const PictureItem &p)
{
    const QSize px = pane->editor()->doc()->imageSize(p.imageId);
    return QSizeF(px.width() * 0.75, px.height() * 0.75);
}

bool takesRotation(const Item &it)
{
    return it.type() == ItemType::Text || it.type() == ItemType::Picture || it.type() == ItemType::Shape || it.type() == ItemType::TextArt || it.type() == ItemType::Equation;
}

// Objects with text of their own that the text options reach: text boxes and shapes.
bool takesTextOptions(const Item &it) { return it.type() == ItemType::Text || it.type() == ItemType::Shape; }

NumberField *measure(QWidget *parent, const char *name, double lo, double hi)
{
    auto *f = new NumberField(parent);
    f->setObjectName(QLatin1String(name));
    f->setMeasure(true);
    f->setRange(lo, hi);
    return f;
}

NumberField *plain(QWidget *parent, const char *name, double lo, double hi, int decimals, const QString &suffix, double step = 1)
{
    auto *f = new NumberField(parent);
    f->setObjectName(QLatin1String(name));
    f->setRange(lo, hi);
    f->setDecimals(decimals);
    f->setStep(step);
    f->setSuffix(suffix);
    return f;
}

QComboBox *choices(QWidget *parent, const char *name, const QStringList &items)
{
    auto *c = new QComboBox(parent);
    c->setObjectName(QLatin1String(name));
    c->addItems(items);
    ignoreWheelUnlessFocused(c);
    return c;
}

} // namespace

void buildSizePage(FormatPane *pane, PanePage *page)
{
    FormatSession *s = pane->session();
    Editor *ed = pane->editor();

    // ---- size
    PaneSection *size = page->addSection(FormatPane::tr("Size"), true, QStringLiteral("size"));
    {
        QWidget *w = size->bodyWidget();
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        auto *height = measure(w, "sizeHeight", 0, 4000);
        auto *width = measure(w, "sizeWidth", 0, 4000);
        auto *rotation = plain(w, "sizeRotation", 0, 359.9, 1, QStringLiteral("°"));
        auto *scaleHeight = plain(w, "scaleHeight", 1, 10000, 0, QStringLiteral("%"));
        auto *scaleWidth = plain(w, "scaleWidth", 1, 10000, 0, QStringLiteral("%"));
        auto *radius = measure(w, "cornerRadius", 0, 4000);
        auto *lock = new QCheckBox(FormatPane::tr("Lock aspect ratio"), w);
        lock->setObjectName(QStringLiteral("lockAspect"));
        form->addRow(FormatPane::tr("Height"), height);
        form->addRow(FormatPane::tr("Width"), width);
        form->addRow(FormatPane::tr("Rotation"), rotation);
        // The point of the object that stays where it is when a typed height or width changes it (the top left corner, unless another is chosen).
        auto *resizeFrom = choices(w, "sizeFrom", {FormatPane::tr("Top left"), FormatPane::tr("Top center"), FormatPane::tr("Top right"), FormatPane::tr("Middle left"),
                                                   FormatPane::tr("Center"), FormatPane::tr("Middle right"), FormatPane::tr("Bottom left"), FormatPane::tr("Bottom center"),
                                                   FormatPane::tr("Bottom right")});
        form->addRow(FormatPane::tr("Resize from"), resizeFrom);
        // (a line has no frame to hold a point of: the choice is off while only lines are selected)
        s->enroll([=] {
            bool other = false;
            for (const Item *it : s->targets(Scope::Selected)) other = other || it->type() != ItemType::Line;
            resizeFrom->setEnabled(other);
        });
        form->addRow(FormatPane::tr("Scale height"), scaleHeight);
        form->addRow(FormatPane::tr("Scale width"), scaleWidth);
        form->addRow(FormatPane::tr("Corner radius"), radius);
        size->body()->addLayout(form);
        size->body()->addWidget(lock);
        const QString label = FormatPane::tr("Size");
        auto base = [resizeFrom] { return QPointF((resizeFrom->currentIndex() % 3) / 2.0, (resizeFrom->currentIndex() / 3) / 2.0); };
        bindNumber(pane, height, label, [](const Item &it) -> std::optional<double> { return it.rect.height(); },
                   [pane, base](Item &it, double v) {
                       QSizeF sz = it.rect.size();
                       if (formatops::keepsProportions(it) && sz.height() > 0) sz.setWidth(sz.width() * v / sz.height());
                       sz.setHeight(v);
                       formatops::resizeFrame(pane->editor(), it, sz, base());
                   }, Scope::Selected, false);
        bindNumber(pane, width, label, [](const Item &it) -> std::optional<double> { return it.rect.width(); },
                   [pane, base](Item &it, double v) {
                       QSizeF sz = it.rect.size();
                       if (formatops::keepsProportions(it) && sz.width() > 0) sz.setHeight(sz.height() * v / sz.width());
                       sz.setWidth(v);
                       formatops::resizeFrame(pane->editor(), it, sz, base());
                   }, Scope::Selected, false);
        bindNumber(pane, rotation, FormatPane::tr("Rotation"), [](const Item &it) -> std::optional<double> {
            return takesRotation(it) ? std::optional<double>(std::fmod(std::fmod(it.rotation, 360.0) + 360.0, 360.0)) : nullopt;
        }, [](Item &it, double v) { it.rotation = std::fmod(std::fmod(v, 360.0) + 360.0, 360.0); }, Scope::Selected, false);
        // A picture is scaled against the size it has in its file; anything else, against the size it has now (so the boxes say 100).
        auto scaleOf = [pane](const Item &it, bool vertical) -> std::optional<double> {
            if (it.type() != ItemType::Picture) return 100.0;
            const auto &p = static_cast<const PictureItem &>(it);
            const QSizeF native = nativeSize(pane, p);
            if (native.isEmpty() || p.imgRect.isEmpty()) return 100.0;
            return vertical ? p.imgRect.height() / native.height() * 100 : p.imgRect.width() / native.width() * 100;
        };
        // What a box says is a percent of the size the object had when the edit began (a held arrow is many changes of one edit, each from the
        // same size); the sizes are forgotten when the edit ends, and the box says 100 again.
        auto began = std::make_shared<QHash<QString, QSizeF>>();
        auto scaleTo = [pane, scaleOf, began](Item &it, double v, bool vertical) {
            QSizeF base = it.rect.size();
            double k;
            if (it.type() == ItemType::Picture) {
                const double now = scaleOf(it, vertical).value_or(100.0);
                if (now <= 0) return;
                k = v / now;
            } else {
                base = *began->insert(it.id, began->value(it.id, it.rect.size()));
                k = v / 100;
            }
            QSizeF sz = base;
            if (vertical) sz.setHeight(base.height() * k);
            else sz.setWidth(base.width() * k);
            if (formatops::keepsProportions(it)) sz = QSizeF(base.width() * k, base.height() * k);
            formatops::resizeFrame(pane->editor(), it, sz);
        };
        bindNumber(pane, scaleHeight, label, [scaleOf](const Item &it) { return scaleOf(it, true); }, [scaleTo](Item &it, double v) { scaleTo(it, v, true); }, Scope::Selected, false);
        bindNumber(pane, scaleWidth, label, [scaleOf](const Item &it) { return scaleOf(it, false); }, [scaleTo](Item &it, double v) { scaleTo(it, v, false); }, Scope::Selected, false);
        for (NumberField *f : {scaleHeight, scaleWidth}) QObject::connect(f, &NumberField::finished, pane, [began] { began->clear(); });
        // A shape with rounded corners has the radius of its corners (held to half of its shorter side).
        bindNumber(pane, radius, FormatPane::tr("Corner Radius"), [](const Item &it) -> std::optional<double> {
            if (it.type() != ItemType::Shape) return nullopt;
            const auto &sh = static_cast<const ShapeItem &>(it);
            return hasCornerRadius(sh.shape) ? std::optional<double>(cornerRadius(sh.shape, sh.adj, sh.rect.size())) : nullopt;
        }, [](Item &it, double v) {
            auto &sh = static_cast<ShapeItem &>(it);
            sh.adj = adjWithCornerRadius(sh.shape, sh.adj, sh.rect.size(), v);
        }, Scope::Selected, false);
        // (a box with no radius to show is blank, not the last one it showed; and with no object that has one the whole row goes)
        s->enroll([=] {
            if (!radius->isEnabled()) radius->setMixed(true);
            form->setRowVisible(radius, radius->isEnabled());
        });
        bindCheck(pane, lock, FormatPane::tr("Lock Aspect Ratio"), [](const Item &it) -> std::optional<bool> { return formatops::keepsProportions(it); },
                  [](Item &it, bool v) {
                      if (it.type() == ItemType::Table) static_cast<TableItem &>(it).lockSize = v;
                      else it.lockAspect = v;
                  });
    }

    // ---- position
    PaneSection *position = page->addSection(FormatPane::tr("Position"), true, QStringLiteral("position"));
    {
        QWidget *w = position->bodyWidget();
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        auto *x = measure(w, "positionX", -4000, 8000);
        auto *y = measure(w, "positionY", -4000, 8000);
        form->addRow(FormatPane::tr("Horizontal position"), x);
        form->addRow(FormatPane::tr("Vertical position"), y);
        // Where the numbers are counted from: the top left corner of the object, or its center (what the boxes show and what a typed number moves).
        auto *from = choices(w, "positionFrom", {FormatPane::tr("Top left corner"), FormatPane::tr("Center")});
        form->addRow(FormatPane::tr("Position from"), from);
        position->body()->addLayout(form);
        const QString label = FormatPane::tr("Position");
        auto offset = [from](const Item &it, bool horizontal) { return from->currentIndex() == 1 ? (horizontal ? it.rect.width() : it.rect.height()) / 2 : 0.0; };
        bindNumber(pane, x, label, [offset](const Item &it) -> std::optional<double> { return it.rect.x() + offset(it, true); },
                   [pane, offset](Item &it, double v) {
                       formatops::moveFrame(pane->editor(), it, v - offset(it, true) - it.rect.x(), 0);
                   }, Scope::Selected, false);
        bindNumber(pane, y, label, [offset](const Item &it) -> std::optional<double> { return it.rect.y() + offset(it, false); },
                   [pane, offset](Item &it, double v) {
                       formatops::moveFrame(pane->editor(), it, 0, v - offset(it, false) - it.rect.y());
                   }, Scope::Selected, false);
        QObject::connect(from, &QComboBox::currentIndexChanged, pane, [s] { s->refresh(); });
    }

    // ---- text box
    PaneSection *text = page->addSection(FormatPane::tr("Text Box"), true, QStringLiteral("textBox"));
    {
        QWidget *w = text->bodyWidget();
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        auto *align = choices(w, "textAlign", {FormatPane::tr("Top"), FormatPane::tr("Top Centered"), FormatPane::tr("Middle"), FormatPane::tr("Middle Centered"),
                                               FormatPane::tr("Bottom"), FormatPane::tr("Bottom Centered")});
        auto *direction = choices(w, "textDirection", {FormatPane::tr("Horizontal"), FormatPane::tr("Rotate all text 90°"), FormatPane::tr("Rotate all text 270°")});
        const bool bestFit = pane->capabilities().bestFit;
        QStringList fits{FormatPane::tr("Do Not Fit"), FormatPane::tr("Shrink text on overflow"), FormatPane::tr("Resize shape to fit text")};
        if (bestFit) fits << FormatPane::tr("Best Fit");
        auto *autofit = choices(w, "textAutofit", fits);
        form->addRow(FormatPane::tr("Vertical alignment"), align);
        form->addRow(FormatPane::tr("Text direction"), direction);
        form->addRow(FormatPane::tr("Fit"), autofit);
        auto *left = measure(w, "marginLeft", 0, 500), *right = measure(w, "marginRight", 0, 500);
        auto *top = measure(w, "marginTop", 0, 500), *bottom = measure(w, "marginBottom", 0, 500);
        form->addRow(FormatPane::tr("Left margin"), left);
        form->addRow(FormatPane::tr("Right margin"), right);
        form->addRow(FormatPane::tr("Top margin"), top);
        form->addRow(FormatPane::tr("Bottom margin"), bottom);
        auto *wrap = new QCheckBox(FormatPane::tr("Wrap text in shape"), w);
        wrap->setObjectName(QStringLiteral("textWrap"));
        auto *columns = plain(w, "textColumns", 1, 16, 0, QString());
        auto *spacing = measure(w, "columnSpacing", 0, 500);
        text->body()->addLayout(form);
        text->body()->addWidget(wrap);
        auto *cform = new QFormLayout();
        cform->setContentsMargins(0, 0, 0, 0);
        cform->addRow(FormatPane::tr("Columns"), columns);
        cform->addRow(FormatPane::tr("Spacing"), spacing);
        text->body()->addLayout(cform);

        const QString label = FormatPane::tr("Text Box");
        bindChoice(pane, align, label, [](const Item &it) -> std::optional<int> {
            if (it.type() == ItemType::Text) {
                const auto &t = static_cast<const TextItem &>(it);
                return int(t.valign) * 2 + (t.centerBlock ? 1 : 0);
            }
            if (it.type() == ItemType::Shape) {
                const auto &t = static_cast<const ShapeItem &>(it);
                return int(t.valign) * 2 + (t.centerBlock ? 1 : 0);
            }
            return nullopt;
        }, [](Item &it, int i) {
            const VAlign v = VAlign(i / 2);
            const bool centered = i % 2;
            if (it.type() == ItemType::Text) {
                auto &t = static_cast<TextItem &>(it);
                t.valign = v;
                t.centerBlock = centered;
            } else if (it.type() == ItemType::Shape) {
                auto &t = static_cast<ShapeItem &>(it);
                t.valign = v;
                t.centerBlock = centered;
            }
        });
        // Text turned a quarter is a text box's; a shape's text is laid out across it.
        bindChoice(pane, direction, label, [](const Item &it) -> std::optional<int> {
            if (it.type() != ItemType::Text) return nullopt;
            const auto &t = static_cast<const TextItem &>(it);
            return t.vertical ? (t.turnedBack ? 2 : 1) : 0;
        }, [](Item &it, int i) {
            auto &t = static_cast<TextItem &>(it);
            t.setDirection(textDirectionFromQuarterTurns(i == 0 ? 0 : i == 1 ? 1 : 3));
        });
        // Shrinking text to fit and growing the box to fit, for a text box and for a shape.
        bindChoice(pane, autofit, label, [bestFit](const Item &it) -> std::optional<int> {
            const int how = Editor::textFitOf(it, bestFit);
            return how < 0 ? nullopt : std::optional<int>(how);
        }, [ed, bestFit](Item &it, int i) {
            if (i != Editor::textFitOf(it, bestFit)) ed->setTextFit(it, i);   // (the choice it has already: nothing changes, not even a stored fit)
        });
        // (a shape has no best fit: the choice is off while one is selected)
        if (bestFit) s->enroll([=] {
            bool shape = false;
            for (const Item *it : s->targets(Scope::Selected)) shape = shape || it->type() == ItemType::Shape;
            if (auto *model = qobject_cast<QStandardItemModel *>(autofit->model())) model->item(3)->setEnabled(!shape);
        });
        auto insetsOf = [](const Item &it) -> std::optional<QMarginsF> {
            if (it.type() == ItemType::Text) return static_cast<const TextItem &>(it).insets;
            if (it.type() == ItemType::Shape) return static_cast<const ShapeItem &>(it).insets;
            return nullopt;
        };
        auto setInsets = [](Item &it, const std::function<void(QMarginsF &)> &change) {
            if (it.type() == ItemType::Text) change(static_cast<TextItem &>(it).insets);
            else if (it.type() == ItemType::Shape) change(static_cast<ShapeItem &>(it).insets);
        };
        bindNumber(pane, left, label, [=](const Item &it) -> std::optional<double> { const auto m = insetsOf(it); return m ? std::optional<double>(m->left()) : nullopt; },
                   [=](Item &it, double v) { setInsets(it, [v](QMarginsF &m) { m.setLeft(v); }); });
        bindNumber(pane, right, label, [=](const Item &it) -> std::optional<double> { const auto m = insetsOf(it); return m ? std::optional<double>(m->right()) : nullopt; },
                   [=](Item &it, double v) { setInsets(it, [v](QMarginsF &m) { m.setRight(v); }); });
        bindNumber(pane, top, label, [=](const Item &it) -> std::optional<double> { const auto m = insetsOf(it); return m ? std::optional<double>(m->top()) : nullopt; },
                   [=](Item &it, double v) { setInsets(it, [v](QMarginsF &m) { m.setTop(v); }); });
        bindNumber(pane, bottom, label, [=](const Item &it) -> std::optional<double> { const auto m = insetsOf(it); return m ? std::optional<double>(m->bottom()) : nullopt; },
                   [=](Item &it, double v) { setInsets(it, [v](QMarginsF &m) { m.setBottom(v); }); });
        bindCheck(pane, wrap, label, [](const Item &it) -> std::optional<bool> {
            if (it.type() == ItemType::Text) return !static_cast<const TextItem &>(it).noWrap;
            if (it.type() == ItemType::Shape) return !static_cast<const ShapeItem &>(it).noWrap;
            return nullopt;
        }, [](Item &it, bool on) {
            if (it.type() == ItemType::Text) static_cast<TextItem &>(it).noWrap = !on;
            else if (it.type() == ItemType::Shape) static_cast<ShapeItem &>(it).noWrap = !on;
        });
        bindNumber(pane, columns, label, [](const Item &it) -> std::optional<double> {
            if (it.type() == ItemType::Text) return static_cast<const TextItem &>(it).columns;
            if (it.type() == ItemType::Shape) return static_cast<const ShapeItem &>(it).columns;
            return nullopt;
        }, [](Item &it, double v) {
            const int n = std::clamp(int(std::lround(v)), 1, 16);
            if (it.type() == ItemType::Text) {
                auto &t = static_cast<TextItem &>(it);
                if (t.columns <= 1 && n > 1 && t.columnGap <= 0) t.columnGap = 18;
                t.columns = n;
            } else if (it.type() == ItemType::Shape) {
                auto &t = static_cast<ShapeItem &>(it);
                if (t.columns <= 1 && n > 1 && t.columnGap <= 0) t.columnGap = 18;
                t.columns = n;
            }
        });
        bindNumber(pane, spacing, label, [](const Item &it) -> std::optional<double> {
            if (it.type() == ItemType::Text && static_cast<const TextItem &>(it).columns > 1) return static_cast<const TextItem &>(it).columnGap;
            if (it.type() == ItemType::Shape && static_cast<const ShapeItem &>(it).columns > 1) return static_cast<const ShapeItem &>(it).columnGap;
            return nullopt;
        }, [](Item &it, double v) {
            if (it.type() == ItemType::Text) static_cast<TextItem &>(it).columnGap = v;
            else if (it.type() == ItemType::Shape) static_cast<ShapeItem &>(it).columnGap = v;
        });
        s->enroll([=] {
            bool any = false;
            for (const Item *it : s->items()) any = any || takesTextOptions(*it);
            text->setVisible(any);
            bool texts = false;
            for (const Item *it : s->items()) texts = texts || it->type() == ItemType::Text;
            direction->setEnabled(texts);
            if (!texts) {   // (a shape's text runs across it)
                direction->setProperty("loading", true);
                direction->setCurrentIndex(0);
                direction->setProperty("loading", false);
            }
        });
    }

    // ---- cells of a table: the cells that are selected, or every cell when only the table is
    PaneSection *cells = page->addSection(FormatPane::tr("Table Cells"), true, QStringLiteral("tableCells"));
    {
        QWidget *w = cells->bodyWidget();
        auto *form = new QFormLayout();
        form->setContentsMargins(0, 0, 0, 0);
        auto *align = choices(w, "cellValign", {FormatPane::tr("Top"), FormatPane::tr("Middle"), FormatPane::tr("Bottom")});
        auto *left = measure(w, "cellMarginLeft", 0, 500), *right = measure(w, "cellMarginRight", 0, 500);
        auto *top = measure(w, "cellMarginTop", 0, 500), *bottom = measure(w, "cellMarginBottom", 0, 500);
        auto *rotate = new QCheckBox(FormatPane::tr("Rotate text by 90°"), w);
        rotate->setObjectName(QStringLiteral("cellRotate"));
        form->addRow(FormatPane::tr("Vertical alignment"), align);
        form->addRow(FormatPane::tr("Left margin"), left);
        form->addRow(FormatPane::tr("Right margin"), right);
        form->addRow(FormatPane::tr("Top margin"), top);
        form->addRow(FormatPane::tr("Bottom margin"), bottom);
        cells->body()->addLayout(form);
        cells->body()->addWidget(rotate);
        const QString label = FormatPane::tr("Table Cells");
        // What the boxes show is the first of the cells (or blank, when the cells differ, as below); a change is made to each of them, and the rows are fitted to what the cells now hold.
        auto firstCell = [ed](const Item &it) -> const TableCell * {
            if (it.type() != ItemType::Table) return nullptr;
            const auto &t = static_cast<const TableItem &>(it);
            const CellRange r = ed->cellsToFormat(&t);
            return r.valid() ? &t.cell(r.r0, r.c0) : nullptr;
        };
        auto change = [ed](Item &it, const std::function<void(TableCell &)> &set) {
            auto &t = static_cast<TableItem &>(it);
            const CellRange r = ed->cellsToFormat(&t);
            for (int i = r.r0; r.valid() && i <= r.r1; ++i)
                for (int j = r.c0; j <= r.c1; ++j) set(t.cell(i, j));
            ed->fitTableRows(&t);
        };
        bindChoice(pane, align, label, [=](const Item &it) -> std::optional<int> { const TableCell *c = firstCell(it); return c ? std::optional<int>(int(c->valign)) : nullopt; },
                   [=](Item &it, int i) { change(it, [i](TableCell &c) { c.valign = VAlign(i); }); });
        auto margin = [&](NumberField *field, double (QMarginsF::*get)() const, void (QMarginsF::*set)(double)) {
            bindNumber(pane, field, label, [=](const Item &it) -> std::optional<double> { const TableCell *c = firstCell(it); return c ? std::optional<double>((c->margins.*get)()) : nullopt; },
                       [=](Item &it, double v) { change(it, [=](TableCell &c) { (c.margins.*set)(v); }); });
        };
        margin(left, &QMarginsF::left, &QMarginsF::setLeft);
        margin(right, &QMarginsF::right, &QMarginsF::setRight);
        margin(top, &QMarginsF::top, &QMarginsF::setTop);
        margin(bottom, &QMarginsF::bottom, &QMarginsF::setBottom);
        bindCheck(pane, rotate, label, [=](const Item &it) -> std::optional<bool> { const TableCell *c = firstCell(it); return c ? std::optional<bool>(c->vertical) : nullopt; },
                  [=](Item &it, bool on) { change(it, [on](TableCell &c) { c.vertical = on; }); });
        // The boxes show what the cells that are selected agree on, and are blank when they differ (then nothing changes until one is set, and it
        // is set on every one of them).
        auto cellsDiffer = [=](const std::function<double(const TableCell &)> &read) {
            bool any = false, differ = false;
            double first = 0;
            for (const Item *it : s->items()) {
                if (it->type() != ItemType::Table) continue;
                const auto &t = static_cast<const TableItem &>(*it);
                const CellRange r = ed->cellsToFormat(&t);
                for (int i = r.r0; r.valid() && i <= r.r1; ++i)
                    for (int j = r.c0; j <= r.c1; ++j) {
                        const double v = read(t.cell(i, j));
                        if (!any) first = v;
                        else if (std::abs(v - first) >= 1e-6) differ = true;
                        any = true;
                    }
            }
            return differ;
        };
        s->enroll([=] {
            if (cellsDiffer([](const TableCell &c) { return double(int(c.valign)); })) {
                align->setProperty("loading", true);
                align->setCurrentIndex(-1);
                align->setProperty("loading", false);
            }
            using Margin = double (QMarginsF::*)() const;
            const std::pair<NumberField *, Margin> sides[] = {{left, &QMarginsF::left}, {right, &QMarginsF::right}, {top, &QMarginsF::top}, {bottom, &QMarginsF::bottom}};
            for (const auto &[field, get] : sides)
                if (cellsDiffer([get](const TableCell &c) { return (c.margins.*get)(); })) field->setMixed(true);
            if (cellsDiffer([](const TableCell &c) { return c.vertical ? 1.0 : 0.0; })) {
                rotate->setProperty("loading", true);
                rotate->setCheckState(Qt::PartiallyChecked);
                rotate->setProperty("shown", int(Qt::PartiallyChecked));
                rotate->setProperty("loading", false);
            }
        });
        s->enroll([=] { cells->setVisible(anyTakes(s->items(), [](const Item &it) { return it.type() == ItemType::Table; })); });
    }

    // ---- link (for a host whose files keep one on any object)
    if (pane->capabilities().objectLink) {
        PaneSection *link = page->addSection(FormatPane::tr("Link"), false, QStringLiteral("link"));
        {
            QWidget *w = link->bodyWidget();
            auto *address = new TextField(w);
            address->setObjectName(QStringLiteral("objectLink"));
            address->setSingleLine(true);
            address->setAccessibleName(FormatPane::tr("Link address"));
            auto *addressLabel = new QLabel(FormatPane::tr("Link address"), w);
            addressLabel->setBuddy(address);
            link->body()->addWidget(addressLabel);
            link->body()->addWidget(address);
            const QString label = FormatPane::tr("Link");
            QObject::connect(address, &TextField::edited, pane, [=](const QString &t) { s->apply(label, [=](Item &it) { it.hyperlink = t; }, Scope::Selected); });
            s->enroll([=] {
                const QVector<Item *> items = s->items();
                bool same = true;
                for (const Item *it : items) same = same && it->hyperlink == items.first()->hyperlink;
                address->setEnabled(!items.isEmpty());
                address->setPlaceholderText(same ? QString() : FormatPane::tr("Different on each object"));
                if (!items.isEmpty() && same) address->setText(items.first()->hyperlink);
                else address->setMixed(!items.isEmpty());
            });
        }
    }

    // ---- alt text
    PaneSection *alt = page->addSection(FormatPane::tr("Alt Text"), false, QStringLiteral("altText"));
    {
        QWidget *w = alt->bodyWidget();
        auto *title = new TextField(w);
        title->setObjectName(QStringLiteral("altTitle"));
        title->setSingleLine(true);
        title->setAccessibleName(FormatPane::tr("Title"));
        auto *description = new TextField(w);
        description->setObjectName(QStringLiteral("altDescription"));
        description->setAccessibleName(FormatPane::tr("Description"));
        auto *decorative = new QCheckBox(FormatPane::tr("Mark as decorative"), w);
        decorative->setObjectName(QStringLiteral("altDecorative"));
        auto *titleLabel = new QLabel(FormatPane::tr("Title"), w);
        titleLabel->setBuddy(title);
        auto *descriptionLabel = new QLabel(FormatPane::tr("Description"), w);
        descriptionLabel->setBuddy(description);
        alt->body()->addWidget(titleLabel);
        alt->body()->addWidget(title);
        alt->body()->addWidget(descriptionLabel);
        alt->body()->addWidget(description);
        alt->body()->addWidget(decorative);
        const QString label = FormatPane::tr("Alt Text");
        auto commit = [=](TextField *field, std::function<void(Item &, const QString &)> set) {
            QObject::connect(field, &TextField::edited, pane, [=](const QString &t) {
                s->apply(label, [=](Item &it) { set(it, t); }, Scope::Selected);
            });
        };
        commit(title, [](Item &it, const QString &t) { it.altTitle = t; });
        commit(description, [](Item &it, const QString &t) { it.altText = t; });
        bindCheck(pane, decorative, label, [](const Item &it) -> std::optional<bool> { return it.decorative; }, [](Item &it, bool v) { it.decorative = v; });
        s->enroll([=] {
            const QVector<Item *> items = s->items();
            bool allDecorative = !items.isEmpty();
            auto show = [&](TextField *field, auto get) {
                bool same = true;
                for (const Item *it : items) same = same && get(*it) == get(*items.first());
                field->setPlaceholderText(same ? QString() : FormatPane::tr("Different on each object"));
                if (!items.isEmpty() && same) field->setText(get(*items.first()));
                else field->setMixed(!items.isEmpty());
            };
            for (const Item *it : items) allDecorative = allDecorative && it->decorative;
            show(title, [](const Item &it) { return it.altTitle; });
            show(description, [](const Item &it) { return it.altText; });
            title->setEnabled(!items.isEmpty() && !allDecorative);
            description->setEnabled(!items.isEmpty() && !allDecorative);
        });
    }
}

} // namespace jp::format
