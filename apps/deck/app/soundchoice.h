#pragma once
// The list a sound is picked from: No Sound, (for an effect) Stop Previous Sound, the sound the shape has, and Other Sound… to pick a file. The effect's dialog and the
// link dialog's click sound both use it.

#include "core/animation.h"

#include <QComboBox>
#include <functional>

namespace jp {

class SoundChoice : public QComboBox {
    Q_OBJECT
public:
    // `stopPrevious`: the list offers the stopping of the sounds before (an effect has it; a click does not).
    explicit SoundChoice(bool stopPrevious, QWidget *parent = nullptr);
    // How Other Sound… picks a file: it asks the person, keeps the file in the presentation, and fills in the sound of the effect it is given; false when nothing was picked.
    void setChooser(const std::function<bool(deck::Anim *)> &chooser) { m_chooser = chooser; }
    void setSound(deck::SoundKind kind, const QString &media, const QString &name);
    // The sound shown picked (None when a file is shown with no bytes kept for it).
    deck::SoundKind kind() const;
    QString media() const { return kind() == deck::SoundKind::File ? m_media : QString(); }
    QString name() const { return kind() == deck::SoundKind::File ? m_name : QString(); }
    // Asks for a file as Other Sound… does; true when one was picked (and is shown).
    bool chooseFile();

private:
    void showFile();
    bool m_stopPrevious;
    QString m_media, m_name;
    std::function<bool(deck::Anim *)> m_chooser;
    int m_shown = 0;
};

} // namespace jp
