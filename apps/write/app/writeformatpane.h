#pragma once
// The Format pane of JeffWrite: the look of the picture, shape, or text box that is selected, in the sections and words of the Format pane of the other programs (Fill, Line, and a picture's
// corrections), made of the same controls (the fill and line editors of libs/shell). It holds no document of its own: the window gives it what the selected object looks like now and a way to
// change it, so each control is one step of Undo, made through the setters of core/pictureops.h. What the file formats of JeffWrite keep is all it offers (a fill of none or one color, an
// outline of one color, and no gradient line).

#include "core/pictureops.h"

#include <QWidget>
#include <functional>
#include <optional>

namespace jp {

class FillEditor;
class LineEditor;
class NumberField;
class PaneFrame;

class WriteFormatPane : public QWidget {
    Q_OBJECT
public:
    struct Host {
        // What the selected object looks like (not valid: nothing the pane can format is selected).
        std::function<write::PictureInfo()> info;
        std::function<ColorScheme()> colors;
        // Runs `change` on the selected object as one step of Undo; false when nothing changed.
        std::function<bool(const std::function<bool(write::WriteDoc &, int)> &)> change;
    };
    explicit WriteFormatPane(const Host &host, QWidget *parent = nullptr);
    PaneFrame *frame() const { return m_frame; }
    // "Format Shape", or "Format Picture" while a picture is selected.
    QString title() const;
    bool hasSelection() const { return m_valid; }
    // The controls again from the selected object.
    void reload();

Q_SIGNALS:
    void closeRequested();
    void escaped();

private:
    void commitFill();
    void commitLine();
    void commitCorrections();
    Host m_host;
    PaneFrame *m_frame;
    FillEditor *m_fill = nullptr;
    LineEditor *m_line = nullptr;
    NumberField *m_brightness = nullptr, *m_contrast = nullptr;
    QWidget *m_fillSection = nullptr;
    // What the selected object has now, and what the controls have made of it so far (a number that is dragged says many values and one step is made when it is let go of).
    Fill m_fillNow, m_fillWant;
    Stroke m_lineNow, m_lineWant;
    double m_brightnessNow = 0, m_contrastNow = 0, m_brightnessWant = 0, m_contrastWant = 0;
    bool m_valid = false, m_loading = false;
    bool m_fillEdited = false, m_lineEdited = false, m_correctionsEdited = false;
};

} // namespace jp
