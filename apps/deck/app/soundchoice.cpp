#include "app/soundchoice.h"

#include <QCoreApplication>

namespace jp {

// (The words are the effect dialog's own, so one translation serves both.)

SoundChoice::SoundChoice(bool stopPrevious, QWidget *parent) : QComboBox(parent), m_stopPrevious(stopPrevious)
{
    addItem(QCoreApplication::translate("jp::AnimationOptionsDialog", "No Sound"), int(deck::SoundKind::None));
    if (stopPrevious) addItem(QCoreApplication::translate("jp::AnimationOptionsDialog", "Stop Previous Sound"), int(deck::SoundKind::StopPrevious));
    addItem(QCoreApplication::translate("jp::AnimationOptionsDialog", "Other Sound…"), -1);
    connect(this, &QComboBox::activated, this, [this](int index) {
        if (itemData(index).toInt() != -1) {
            m_shown = index;
            return;
        }
        // Other Sound: a file is picked and kept; if none is, the entry before stays.
        chooseFile();
        setCurrentIndex(m_shown);
    });
}

void SoundChoice::showFile()
{
    const QString text = m_name.isEmpty() ? QCoreApplication::translate("jp::AnimationOptionsDialog", "Sound") : m_name;
    const int file = findData(int(deck::SoundKind::File));
    if (file >= 0) setItemText(file, text);
    else insertItem(count() - 1, text, int(deck::SoundKind::File));
    m_shown = findData(int(deck::SoundKind::File));
    setCurrentIndex(m_shown);
}

void SoundChoice::setSound(deck::SoundKind kind, const QString &media, const QString &name)
{
    m_media = media;
    m_name = name;
    const int file = findData(int(deck::SoundKind::File));
    if (file >= 0) removeItem(file);
    if (kind == deck::SoundKind::File && !media.isEmpty()) showFile();
    else setCurrentIndex(std::max(0, findData(int(kind == deck::SoundKind::StopPrevious && m_stopPrevious ? kind : deck::SoundKind::None))));
    m_shown = currentIndex();
}

deck::SoundKind SoundChoice::kind() const
{
    const int kind = currentData().toInt();
    return kind == int(deck::SoundKind::File) && !m_media.isEmpty() ? deck::SoundKind::File : kind == int(deck::SoundKind::StopPrevious) ? deck::SoundKind::StopPrevious : deck::SoundKind::None;
}

bool SoundChoice::chooseFile()
{
    deck::Anim picked;
    if (!m_chooser || !m_chooser(&picked) || picked.sound != deck::SoundKind::File || picked.soundMedia.isEmpty()) return false;
    m_media = picked.soundMedia;
    m_name = picked.soundName;
    showFile();
    return true;
}

} // namespace jp
