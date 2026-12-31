#pragma once
// The Format pane of JeffWrite: the look of the picture, shape, or text box that is selected, in the sections and words of the Format pane of the other programs (Fill, Line, Size, and a picture's
// corrections), made of the same controls (the fill and line editors of libs/shell). It holds no document of its own: the window gives it what the selected object looks like now and a way to
// change it, so each control is one step of Undo for all the selected objects it fits, made through the setters of core/pictureops.h. What the file formats of JeffWrite keep is all it offers (a fill of none or one color, an
// outline of one color, and no gradient line).

#include "core/pictureops.h"

#include <QWidget>
#include <QVector>
#include <functional>

class QCheckBox;

namespace jp {

class FillEditor;
class LineEditor;
class NumberField;
class PaneFrame;

class WriteFormatPane : public QWidget {
    Q_OBJECT
public:
    // One object the pane formats.
    struct Target {
        int position = -1;
        write::PictureInfo info;
    };
    struct Host {
        // The objects the pane is for, in the order of the selection (none: nothing the pane can format is selected).
        std::function<QVector<Target>()> targets;
        std::function<ColorScheme()> colors;
        // Runs `change` on the selected objects as one step of Undo (it is given the positions of the objects now selected, and does what it does to those of the pane's targets); false when nothing changed.
        std::function<bool(const std::function<bool(write::WriteDoc &, const QVector<int> &)> &)> change;
        // Lock Aspect Ratio of the ribbon's Size boxes (one setting of the window): whether it is on, and turning it on or off.
        std::function<bool()> lockAspect;
        std::function<void(bool)> setLockAspect;
    };
    explicit WriteFormatPane(const Host &host, QWidget *parent = nullptr);
    PaneFrame *frame() const { return m_frame; }
    // "Format Shape", or "Format Picture" while only pictures are selected.
    QString title() const;
    bool hasSelection() const { return !m_now.isEmpty(); }
    // The controls again from the selected objects.
    void reload();

Q_SIGNALS:
    void closeRequested();
    void escaped();

private:
    struct Look {
        int position = -1;
        bool picture = false;
        Fill fill;
        Stroke line;
        double brightness = 0, contrast = 0;
        double width = 0, height = 0, rotation = 0;
    };
    void commitFill();
    void commitLine();
    void commitCorrections();
    void commitSize();
    void commitRotation();
    QVector<Look> shapes() const;
    QVector<Look> pictures() const;
    Host m_host;
    PaneFrame *m_frame;
    FillEditor *m_fill = nullptr;
    LineEditor *m_line = nullptr;
    NumberField *m_brightness = nullptr, *m_contrast = nullptr;
    QWidget *m_fillSection = nullptr;
    NumberField *m_height = nullptr, *m_width = nullptr, *m_rotation = nullptr;
    QCheckBox *m_lock = nullptr;
    // What the selected objects have now, and (while a control is part way through a change) what the controls have made of the fill and the line of each so far: a number that is dragged says many values and one step is made when it is let go of.
    QVector<Look> m_now;
    QVector<Fill> m_fillWant;
    QVector<Stroke> m_lineWant;
    double m_brightnessWant = 0, m_contrastWant = 0;
    double m_heightWant = 0, m_widthWant = 0, m_rotationWant = 0;
    bool m_loading = false;
    bool m_fillEdited = false, m_lineEdited = false, m_brightnessEdited = false, m_contrastEdited = false;
    bool m_heightEdited = false, m_widthEdited = false, m_rotationEdited = false;
};

} // namespace jp
