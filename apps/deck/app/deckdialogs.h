#pragma once
// JeffDeck's small dialogs: Header & Footer, Format Background, and the
// size of a new table.

#include "core/animation.h"
#include "core/color.h"
#include "core/deck.h"
#include "core/printheaderfooter.h"

#include "app/propertyeditors.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include <QDialog>
#include <functional>

class QCheckBox;
class QLabel;
class QLineEdit;
class QSpinBox;

namespace jp {

class ColorButton;
class LinkTargetPicker;
class SoundChoice;
class PrintHeaderFooterPanel;

// What to show on the slides (the date, the slide number, a line of text),
// for the slide being edited (Apply) or for all of them (Apply to All).
class HeaderFooterDialog : public QDialog {
    Q_OBJECT
public:
    // With `notes` given, the window has two tabs, Slide and Notes and Handouts (what is printed at the top and bottom of those pages). When `handouts`
    // is given too and is not the same as `notes`, the second tab shows both sets, in a tab each; otherwise it shows one set for both.
    HeaderFooterDialog(const deck::FooterOptions &options, QWidget *parent = nullptr, const deck::PrintHeaderFooter *notes = nullptr, const deck::PrintHeaderFooter *handouts = nullptr);
    deck::FooterOptions options() const;
    // What the Notes and Handouts tab says for the notes pages or the handouts (the choice as it was given when there is no such tab).
    deck::PrintHeaderFooter printChoice(deck::PrintedPages pages) const;
    // Whether Apply to All was chosen (else Apply, to the slide being edited).
    bool applyToAll() const { return m_all; }

private:
    QCheckBox *m_date, *m_number, *m_footer, *m_skipTitle;
    QLineEdit *m_text;
    PrintHeaderFooterPanel *m_print = nullptr, *m_printHandouts = nullptr;   // (the second only when the two sets differ)
    deck::FooterOptions m_start;   // as it was given: what the dialog doesn't show (a date's text, the field's code, ...) is given back as it was
    bool m_all = false;
};

// The boxes for what to print at the top and bottom of notes pages and handouts: the date, a header, a footer, and the page number.
class PrintHeaderFooterPanel : public QWidget {
    Q_OBJECT
public:
    PrintHeaderFooterPanel(const deck::PrintHeaderFooter &start, QWidget *parent = nullptr);
    deck::PrintHeaderFooter choice() const;

private:
    QCheckBox *m_date, *m_header, *m_footer, *m_number;
    QLineEdit *m_dateText, *m_headerText, *m_footerText;
};

// The same, in a window of its own (from the File screen's Print page).
class PrintHeaderFooterDialog : public QDialog {
    Q_OBJECT
public:
    PrintHeaderFooterDialog(const deck::PrintHeaderFooter &start, QWidget *parent = nullptr);
    deck::PrintHeaderFooter choice() const { return m_panel->choice(); }

private:
    PrintHeaderFooterPanel *m_panel;
};

// A solid color for the background of the slide being edited (Apply) or of
// every slide (Apply to All).
class BackgroundDialog : public QDialog {
    Q_OBJECT
public:
    // `current`: what the page shows now. `images` shows a picture fill's picture; `pickPicture` asks for a picture and gives the id it is kept under (empty when none is chosen).
    BackgroundDialog(const Fill &current, const ColorScheme &scheme, const ImageLookup &images = {}, const std::function<QString()> &pickPicture = {}, QWidget *parent = nullptr);
    BackgroundDialog(const QColor &current, const ColorScheme &scheme, QWidget *parent = nullptr);
    // The fill chosen: solid, gradient (linear or radial, with its stops), picture, or pattern.
    Fill fill() const { return m_fill; }
    bool applyToAll() const { return m_all; }
    // The Hide background graphics box: the pictures and shapes of the slide masters under the page stop showing.
    void setHideGraphics(bool hide);
    bool hideGraphics() const;
    // Whether Reset Background was pressed (the background goes back to the layout's).
    bool resetRequested() const { return m_reset; }
    FillEditor *fillEditor() const { return m_editor; }

private:
    QCheckBox *m_hide;
    FillEditor *m_editor;
    Fill m_fill;
    std::function<QString()> m_pick;
    bool m_reset = false;
    bool m_all = false;
};

// Insert > Link (Ctrl+K): a web page, an email address, a place in the presentation (the next, previous, first, or last slide, a numbered slide, or the end of the show), or a
// file. `current` is the link now there (see office/hyperlink.h), `slides` how many slides the presentation has.
class LinkDialog : public QDialog {
    Q_OBJECT
public:
    // `shows`: the custom shows (their ids and names) a link can play.
    LinkDialog(const QString &current, int slides, const QVector<QPair<int, QString>> &shows = {}, QWidget *parent = nullptr);
    // The link chosen ("" with nothing typed), and whether Remove Link was pressed.
    QString link() const;
    bool removed() const { return m_removed; }
    // The words shown for a link with no selected words to carry it.
    QString displayText() const;
    void setDisplayShown(const QString &text, bool shown);
    // OK makes the new presentation when that is the kind of link chosen.
    void accept() override;
    // For an object (not words): the box offers the sound a click on it plays, the one it has now (media id and file name, empty for none); `chooser` picks a file for
    // Other Sound… and keeps it in the presentation.
    // `stops`: the click stops the sounds that play (the list's Stop Previous Sound).
    void offerClickSound(const QString &media, const QString &name, bool stops, const std::function<bool(deck::Anim *)> &chooser);
    // The sound chosen (empty for none), whether the click stops the sounds instead, and whether that is not what the box began with. With the box unchecked, or No Sound
    // chosen, there is no sound and no stopping.
    QString clickSoundMedia() const;
    bool clickStopsSound() const;
    QString clickSoundName() const;
    bool clickSoundChanged() const;

private:
    LinkTargetPicker *m_picker;
    QCheckBox *m_playSound = nullptr;
    SoundChoice *m_soundList = nullptr;
    QString m_soundWas;
    bool m_stopsWas = false;
    QLineEdit *m_display;
    QLabel *m_displayLabel, *m_problem;
    bool m_removed = false;
};

// Design > Slide Size > Custom Slide Size: a size from the list or a width and height of its own (inches), and the slide's orientation.
class SlideSizeDialog : public QDialog {
    Q_OBJECT
public:
    SlideSizeDialog(const QSizeF &current, bool notesPortrait = true, int firstNumber = 1, QWidget *parent = nullptr);
    // The size in points.
    QSizeF size() const;
    bool isPortrait() const;
    // The notes pages' orientation.
    bool notesPortrait() const { return m_notesPortrait->isChecked(); }
    // The number the first slide counts from.
    int firstNumber() const { return m_first->value(); }

private:
    void showPreset(int index);
    void orientationChosen(bool portrait);
    QComboBox *m_preset;
    QDoubleSpinBox *m_width, *m_height;
    QRadioButton *m_landscape, *m_portrait, *m_notesLandscape, *m_notesPortrait;
    QSpinBox *m_first;
    bool m_loading = false;
    QSizeF m_was;
    QSizeF m_exact;   // the size of a printer's paper chosen from the list, exactly (the boxes show it rounded); empty when none is
};

// Rows and columns for Insert > Table > Insert Table.
class TableSizeDialog : public QDialog {
    Q_OBJECT
public:
    explicit TableSizeDialog(QWidget *parent = nullptr);
    int rows() const;
    int columns() const;

private:
    QSpinBox *m_rows, *m_cols;
};

} // namespace jp
