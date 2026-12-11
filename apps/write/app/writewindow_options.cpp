// JeffWrite's pages of Options (after the shared General and Proofing pages): Save (the kind new documents are saved as, how often recovery information is kept, and the folder
// the file boxes start in) and Display (what a window starts with on the screen).

#include "app/saveoptions.h"
#include "app/writewindow.h"

#include "app/pageview.h"
#include "app/privacy.h"
#include "app/ruler.h"
#include "app/plaintext.h"
#include "app/settings.h"
#include "app/stylearea.h"
#include "app/widgets.h"
#include "app/writeoutlineview.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <memory>

namespace jp {

namespace {
// The kinds of formatting mark Options > Display can keep on, with the words for each (the bit, the name the box has, and its label).
struct MarkKind {
    int bit;
    const char *name;
    const char *label;
};
const MarkKind *markKinds(int *count)
{
    static const MarkKind kinds[] = {{tp::special::Tab, "alwaysTabs", QT_TRANSLATE_NOOP("Dialogs", "Tab characters")},
                                     {tp::special::Space, "alwaysSpaces", QT_TRANSLATE_NOOP("Dialogs", "Spaces")},
                                     {tp::special::Paragraph, "alwaysParagraphs", QT_TRANSLATE_NOOP("Dialogs", "Paragraph marks")},
                                     {tp::special::Hidden, "alwaysHidden", QT_TRANSLATE_NOOP("Dialogs", "Hidden text")},
                                     {tp::special::OptionalHyphen, "alwaysHyphens", QT_TRANSLATE_NOOP("Dialogs", "Optional hyphens")},
                                     {tp::special::Anchor, "alwaysAnchors", QT_TRANSLATE_NOOP("Dialogs", "Object anchors")}};
    *count = int(sizeof(kinds) / sizeof(kinds[0]));
    return kinds;
}
} // namespace

void WriteWindow::applyDisplayDefaults()
{
    m_view->setAlwaysMarks(Settings::get().value(QStringLiteral("view/alwaysMarks"), 0).toInt());
    const bool marks = Settings::get().value(QStringLiteral("view/marks"), false).toBool();
    const bool grid = Settings::get().value(QStringLiteral("view/gridlines"), false).toBool();
    act(QStringLiteral("view.marks"))->setChecked(marks);
    m_view->setShowMarks(marks);
    act(QStringLiteral("table.gridlines"))->setChecked(grid);
    m_view->setShowGridlines(grid);
    m_view->setFieldShading(Settings::get().value(QStringLiteral("view/fieldShading"), 2).toInt());
    const int styleArea = Settings::get().value(QStringLiteral("view/styleAreaWidth"), 0).toInt();
    m_view->setStyleAreaWidth(styleArea);
    m_outline->setStyleAreaWidth(styleArea);
}

void WriteWindow::applyEditingDefaults()
{
    m_view->setLinkNeedsCtrl(Settings::get().value(QStringLiteral("edit/ctrlClickLinks"), true).toBool());
    m_view->setDragTextOption(Settings::get().value(QStringLiteral("edit/dragText"), true).toBool());
    m_view->setSelectWholeWordOption(Settings::get().value(QStringLiteral("edit/selectWholeWord"), write::PageView::kSelectWholeWordDefault).toBool());
    m_view->setSmartParagraphOption(Settings::get().value(QStringLiteral("edit/smartParagraph"), write::PageView::kSmartParagraphDefault).toBool());
    m_view->setTypingReplaces(Settings::get().value(QStringLiteral("edit/typingReplaces"), true).toBool());
    m_view->setInsertKeyOvertype(Settings::get().value(QStringLiteral("edit/insertKey"), false).toBool());
}

QVector<OptionsPage> WriteWindow::optionsPages()
{
    struct Fields {
        QCheckBox *marks = nullptr, *grid = nullptr, *updateBeforePrint = nullptr;
        QComboBox *fieldShading = nullptr;
        MeasureSpin *styleArea = nullptr;
        QVector<QCheckBox *> always;   // one for each of the marks of displayMarkKinds()
        QComboBox *units = nullptr;
        QCheckBox *wholeWord = nullptr, *smartParagraph = nullptr;
        PasteDefaultsSection *pasteDefaults = nullptr;
        QComboBox *pasteLists = nullptr, *pasteCells = nullptr;
        QCheckBox *ctrlLinks = nullptr, *dragText = nullptr, *replaces = nullptr, *insertKey = nullptr, *privacy = nullptr, *smart = nullptr, *embedFonts = nullptr, *detectLanguage = nullptr;
    };
    auto f = std::make_shared<Fields>();
    QVector<OptionsPage> pages;
    pages << saveOptionsPage({{QStringLiteral("docx"), QCoreApplication::translate("Dialogs", "Document (*.docx)")}, {QStringLiteral("odt"), QCoreApplication::translate("Dialogs", "OpenDocument Text (*.odt)")}},
                             [f](QFormLayout *form, QWidget *page) {
                                 f->embedFonts = new QCheckBox(QCoreApplication::translate("Dialogs", "Save fonts in the file"), page);
                                 f->embedFonts->setObjectName(QStringLiteral("embedFonts"));
                                 const QString about = QCoreApplication::translate("Dialogs", "Puts the fonts that come with the program, and that the text uses, in a saved .docx file, so the text looks the same on a computer that doesn't have them. "
                                                                                              "It makes the file larger. A font whose license does not allow it is left out, and fonts every computer has are never put in.");
                                 f->embedFonts->setToolTip(jp::plainToolTip(about));
                                 f->embedFonts->setWhatsThis(jp::plainToolTip(about));
                                 f->embedFonts->setAccessibleDescription(about);
                                 f->embedFonts->setChecked(Settings::get().value(QStringLiteral("save/embedFonts"), false).toBool());
                                 form->addRow(f->embedFonts);
                                 f->privacy = privacy::makeOption(page, QStringLiteral("removePersonalOnSave"));
                                 form->addRow(f->privacy);
                             },
                             [f] {
                                 Settings::get().setValue(QStringLiteral("save/embedFonts"), f->embedFonts->isChecked());
                                 privacy::setRemoveOnSave(f->privacy->isChecked());
                             });
    pages << OptionsPage{QCoreApplication::translate("Dialogs", "Display"), [f] {
        Settings &st = Settings::get();
        auto *page = new QWidget();
        auto *form = new QFormLayout(page);
        f->marks = new QCheckBox(QCoreApplication::translate("Dialogs", "Show formatting marks (¶) when a window opens"), page);
        f->marks->setObjectName(QStringLiteral("startWithMarks"));
        f->marks->setChecked(st.value(QStringLiteral("view/marks"), false).toBool());
        form->addRow(f->marks);
        form->addRow(new QLabel(QCoreApplication::translate("Dialogs", "Always show these formatting marks on the screen"), page));
        int n = 0;
        const MarkKind *kinds = markKinds(&n);
        const int kept = st.value(QStringLiteral("view/alwaysMarks"), 0).toInt();
        f->always.clear();
        for (int i = 0; i < n; ++i) {
            auto *box = new QCheckBox(QCoreApplication::translate("Dialogs", kinds[i].label), page);
            box->setObjectName(QString::fromLatin1(kinds[i].name));
            box->setChecked((kept & kinds[i].bit) != 0);
            f->always << box;
            form->addRow(box);
        }
        f->grid = new QCheckBox(QCoreApplication::translate("Dialogs", "Show table gridlines when a window opens"), page);
        f->grid->setObjectName(QStringLiteral("startWithGridlines"));
        f->grid->setChecked(st.value(QStringLiteral("view/gridlines"), false).toBool());
        form->addRow(f->grid);
        f->fieldShading = new QComboBox(page);
        f->fieldShading->setObjectName(QStringLiteral("fieldShading"));
        f->fieldShading->setAccessibleName(QCoreApplication::translate("Dialogs", "Field shading"));
        f->fieldShading->addItem(QCoreApplication::translate("Dialogs", "Never"), 0);
        f->fieldShading->addItem(QCoreApplication::translate("Dialogs", "Always"), 1);
        f->fieldShading->addItem(QCoreApplication::translate("Dialogs", "When selected"), 2);
        f->fieldShading->setCurrentIndex(std::clamp(st.value(QStringLiteral("view/fieldShading"), 2).toInt(), 0, 2));
        form->addRow(QCoreApplication::translate("Dialogs", "Field shading"), f->fieldShading);
        f->updateBeforePrint = new QCheckBox(QCoreApplication::translate("Dialogs", "Update fields before printing"), page);
        f->updateBeforePrint->setObjectName(QStringLiteral("updateFieldsBeforePrinting"));
        f->updateBeforePrint->setChecked(st.value(QStringLiteral("print/updateFields"), false).toBool());
        form->addRow(f->updateBeforePrint);
        // (The width is kept in pixels, the strip's own measure; the box shows it in the person's units, a pixel being 3/4 of a point.)
        constexpr double kPointsPerPixel = 0.75;
        f->styleArea = new MeasureSpin(page);
        f->styleArea->setObjectName(QStringLiteral("styleAreaWidth"));
        f->styleArea->setRange(0, write::StyleArea::kMostWidth * kPointsPerPixel);
        f->styleArea->setSpecialValueText(QCoreApplication::translate("Dialogs", "Hidden"));
        f->styleArea->setPoints(st.value(QStringLiteral("view/styleAreaWidth"), 0).toInt() * kPointsPerPixel);
        // (Nothing between hidden and the least width: going down from the least hides the strip, and going up from hidden stops at the least.)
        auto last = std::make_shared<double>(f->styleArea->value());
        const double least = write::StyleArea::kLeastWidth * kPointsPerPixel;
        connect(f->styleArea, &QDoubleSpinBox::valueChanged, f->styleArea, [box = f->styleArea, last, least](double v) {
            const double before = *last;
            *last = v;
            if (v > 0 && v < least) {
                *last = before >= least ? 0 : least;
                box->setValue(*last);
            }
        });
        f->styleArea->setAccessibleName(QCoreApplication::translate("Dialogs", "Style area width in Draft and Outline views"));
        form->addRow(QCoreApplication::translate("Dialogs", "Style area width in Draft and Outline views"), f->styleArea);
        return page;
    }, [this, f] {
        Settings::get().setValue(QStringLiteral("view/marks"), f->marks->isChecked());
        Settings::get().setValue(QStringLiteral("view/gridlines"), f->grid->isChecked());
        Settings::get().setValue(QStringLiteral("view/fieldShading"), f->fieldShading->currentData().toInt());
        Settings::get().setValue(QStringLiteral("print/updateFields"), f->updateBeforePrint->isChecked());
        const int styleWidth = int(std::lround(f->styleArea->value() / 0.75));
        Settings::get().setValue(QStringLiteral("view/styleAreaWidth"), styleWidth <= 0 ? 0 : std::clamp(styleWidth, int(write::StyleArea::kLeastWidth), int(write::StyleArea::kMostWidth)));
        int n = 0, bits = 0;
        const MarkKind *kinds = markKinds(&n);
        for (int i = 0; i < n && i < f->always.size(); ++i)
            if (f->always[i]->isChecked()) bits |= kinds[i].bit;
        Settings::get().setValue(QStringLiteral("view/alwaysMarks"), bits);
        applyDisplayDefaults();
    }};
    pages << OptionsPage{QCoreApplication::translate("Dialogs", "Advanced"), [f] {
        auto *page = new QWidget();
        auto *form = new QFormLayout(page);
        f->units = new QComboBox(page);
        f->units->setObjectName(QStringLiteral("measurementUnits"));
        f->units->addItem(QCoreApplication::translate("Dialogs", "Inches"), int(Unit::Inch));
        f->units->addItem(QCoreApplication::translate("Dialogs", "Centimeters"), int(Unit::Centimeter));
        f->units->addItem(QCoreApplication::translate("Dialogs", "Millimeters"), int(Unit::Millimeter));
        f->units->addItem(QCoreApplication::translate("Dialogs", "Points"), int(Unit::Point));
        f->units->addItem(QCoreApplication::translate("Dialogs", "Picas"), int(Unit::Pica));
        f->units->setCurrentIndex(std::max(0, f->units->findData(int(Settings::get().unit()))));
        form->addRow(QCoreApplication::translate("Dialogs", "Show measurements in"), f->units);
        f->ctrlLinks = new QCheckBox(QCoreApplication::translate("Dialogs", "Use Ctrl+click to follow a link"), page);
        f->ctrlLinks->setObjectName(QStringLiteral("ctrlClickLinks"));
        f->ctrlLinks->setChecked(Settings::get().value(QStringLiteral("edit/ctrlClickLinks"), true).toBool());
        form->addRow(f->ctrlLinks);
        f->dragText = new QCheckBox(QCoreApplication::translate("Dialogs", "Allow text to be dragged and dropped"), page);
        f->dragText->setObjectName(QStringLiteral("dragText"));
        f->dragText->setChecked(Settings::get().value(QStringLiteral("edit/dragText"), true).toBool());
        form->addRow(f->dragText);
        f->wholeWord = new QCheckBox(QCoreApplication::translate("Dialogs", "When selecting, automatically select the whole word"), page);
        f->wholeWord->setObjectName(QStringLiteral("selectWholeWord"));
        f->wholeWord->setChecked(Settings::get().value(QStringLiteral("edit/selectWholeWord"), write::PageView::kSelectWholeWordDefault).toBool());
        form->addRow(f->wholeWord);
        f->smartParagraph = new QCheckBox(QCoreApplication::translate("Dialogs", "Use smart paragraph selection"), page);
        f->smartParagraph->setObjectName(QStringLiteral("smartParagraphSelection"));
        f->smartParagraph->setChecked(Settings::get().value(QStringLiteral("edit/smartParagraph"), write::PageView::kSmartParagraphDefault).toBool());
        form->addRow(f->smartParagraph);
        f->replaces = new QCheckBox(QCoreApplication::translate("Dialogs", "Typing replaces the selected text"), page);
        f->replaces->setObjectName(QStringLiteral("typingReplaces"));
        f->replaces->setChecked(Settings::get().value(QStringLiteral("edit/typingReplaces"), true).toBool());
        form->addRow(f->replaces);
        f->insertKey = new QCheckBox(QCoreApplication::translate("Dialogs", "Use the Insert key to turn overtype mode on and off"), page);
        f->insertKey->setObjectName(QStringLiteral("insertKeyOvertype"));
        f->insertKey->setChecked(Settings::get().value(QStringLiteral("edit/insertKey"), false).toBool());
        form->addRow(f->insertKey);
        f->smart = new QCheckBox(QCoreApplication::translate("Dialogs", "Smart cut and paste (fix the spaces round words that are moved)"), page);
        f->smart->setObjectName(QStringLiteral("smartCutPaste"));
        f->smart->setChecked(Settings::get().value(QStringLiteral("edit/smartCutPaste"), true).toBool());
        form->addRow(f->smart);
        f->detectLanguage = new QCheckBox(QCoreApplication::translate("Dialogs", "Detect the language as you type"), page);
        f->detectLanguage->setObjectName(QStringLiteral("detectLanguage"));
        const QString detectAbout = QCoreApplication::translate("Dialogs", "When sentences you type are in a language other than the document's, they are marked as that language, so their spelling is checked in it. "
                                                                           "Undo takes the mark back. Text that already has a language is left alone, and nothing is marked while changes are tracked.");
        f->detectLanguage->setToolTip(jp::plainToolTip(detectAbout));
        f->detectLanguage->setWhatsThis(jp::plainToolTip(detectAbout));
        f->detectLanguage->setAccessibleDescription(detectAbout);
        f->detectLanguage->setChecked(detectLanguageAsYouType());
        form->addRow(f->detectLanguage);
        form->addRow(new QLabel(QCoreApplication::translate("Dialogs", "What Paste does, by where the content came from"), page));
        f->pasteDefaults = new PasteDefaultsSection(write::PageView::pasteDefaultRows(), page);
        form->addRow(f->pasteDefaults);
        // (A list item pasted beside a list, and spreadsheet cells: the choices the Paste Options button offers, as the default of Paste.)
        f->pasteLists = new QComboBox(page);
        f->pasteLists->setObjectName(QStringLiteral("pasteDefaultLists"));
        f->pasteLists->addItem(QCoreApplication::translate("jp::write::PageView", "As they come"), -1);
        for (const auto &choice : {std::pair<const char *, int>(QT_TRANSLATE_NOOP("jp::write::PageView", "Continue List"), int(write::ListPaste::Continue)), {QT_TRANSLATE_NOOP("jp::write::PageView", "New List"), int(write::ListPaste::New)},
                                   {QT_TRANSLATE_NOOP("jp::write::PageView", "Merge List"), int(write::ListPaste::Merge)}})
            f->pasteLists->addItem(QCoreApplication::translate("jp::write::PageView", choice.first), choice.second);
        f->pasteLists->setCurrentIndex(std::max(0, f->pasteLists->findData(Settings::get().value(QStringLiteral("edit/pasteDefaultLists"), -1).toInt())));
        form->addRow(QCoreApplication::translate("jp::write::PageView", "Pasting list items next to a list"), f->pasteLists);
        f->pasteCells = new QComboBox(page);
        f->pasteCells->setObjectName(QStringLiteral("pasteDefaultCells"));
        f->pasteCells->addItem(QCoreApplication::translate("jp::write::PageView", "With their look"), write::PageView::kCellsWithTheirLook);
        f->pasteCells->addItem(QCoreApplication::translate("jp::write::PageView", "As words"), -1);
        for (const auto &choice : {std::pair<const char *, int>(QT_TRANSLATE_NOOP("jp::write::PageView", "Table"), int(write::TablePaste::NewTable)), {QT_TRANSLATE_NOOP("jp::write::PageView", "Nest Table"), int(write::TablePaste::Nest)},
                                   {QT_TRANSLATE_NOOP("jp::write::PageView", "Merge Table"), int(write::TablePaste::Merge)}, {QT_TRANSLATE_NOOP("jp::write::PageView", "Insert as New Rows"), int(write::TablePaste::NewRows)},
                                   {QT_TRANSLATE_NOOP("jp::write::PageView", "Overwrite Cells"), int(write::TablePaste::Overwrite)}})
            f->pasteCells->addItem(QCoreApplication::translate("jp::write::PageView", choice.first), choice.second);
        f->pasteCells->setCurrentIndex(std::max(0, f->pasteCells->findData(Settings::get().value(QStringLiteral("edit/pasteDefaultCells"), write::PageView::kCellsWithTheirLook).toInt())));
        form->addRow(QCoreApplication::translate("jp::write::PageView", "Pasting spreadsheet cells"), f->pasteCells);
        return page;
    }, [this, f] {
        Settings::get().setUnit(static_cast<Unit>(f->units->currentData().toInt()));
        Settings::get().setValue(QStringLiteral("edit/smartCutPaste"), f->smart->isChecked());
        setDetectLanguageAsYouType(f->detectLanguage->isChecked());
        f->pasteDefaults->apply();
        Settings::get().setValue(QStringLiteral("edit/pasteDefaultLists"), f->pasteLists->currentData().toInt());
        Settings::get().setValue(QStringLiteral("edit/pasteDefaultCells"), f->pasteCells->currentData().toInt());
        m_ruler->update();   // (the ruler's marks are in the unit chosen)
        Settings::get().setValue(QStringLiteral("edit/ctrlClickLinks"), f->ctrlLinks->isChecked());
        Settings::get().setValue(QStringLiteral("edit/dragText"), f->dragText->isChecked());
        Settings::get().setValue(QStringLiteral("edit/typingReplaces"), f->replaces->isChecked());
        Settings::get().setValue(QStringLiteral("edit/selectWholeWord"), f->wholeWord->isChecked());
        Settings::get().setValue(QStringLiteral("edit/smartParagraph"), f->smartParagraph->isChecked());
        Settings::get().setValue(QStringLiteral("edit/insertKey"), f->insertKey->isChecked());
        applyEditingDefaults();
    }};
    return pages;
}

} // namespace jp
