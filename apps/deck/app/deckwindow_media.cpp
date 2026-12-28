// Movies and sounds in JeffDeck's window: Insert > Video and Audio, and the
// Playback tab, which shows while one is selected.

#include "app/deckwindow.h"

#include "app/deckcanvas.h"
#include "app/deckinfo.h"
#include "app/editor.h"
#include "app/editormedia.h"
#include "app/icons.h"
#include "app/mediadialogs.h"
#include "app/mediaplayer.h"
#include "app/ribbon.h"
#include "app/ribbonbuilder.h"
#include "app/settings.h"
#include "core/captions.h"
#include "core/media.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QInputDialog>
#include <QLocale>
#include <QMessageBox>
#include <QStandardPaths>
#include <algorithm>
#include "app/plaintext.h"

namespace jp {

namespace {

// The most a movie or sound put on a slide may be: it is kept in memory with the presentation, and written into its file.
constexpr qint64 kMaxMediaBytes = qint64(1) << 30;

PictureItem *selectedMedia(Editor *ed)
{
    if (!ed->masterView().isEmpty()) return nullptr;
    Item *one = ed->single();
    if (!one || one->type() != ItemType::Picture) return nullptr;
    auto *pic = static_cast<PictureItem *>(one);
    return pic->mediaKind.isEmpty() || (pic->mediaId.isEmpty() && pic->mediaLink.isEmpty()) ? nullptr : pic;
}

deck::MediaPlay currentPlay(Editor *ed)
{
    const PictureItem *pic = selectedMedia(ed);
    return pic ? deck::mediaPlayOf(*ed->doc()->pages[ed->currentPage()], *pic) : deck::MediaPlay();
}

} // namespace

void DeckWindow::createMediaActions()
{
    mk("insert.video", tr("Video on This Device…"), "video", QKeySequence(), [this] { insertMediaFromFile(QStringLiteral("video")); });
    mk("insert.audio", tr("Audio on This Device…"), "volume-2", QKeySequence(), [this] { insertMediaFromFile(QStringLiteral("audio")); });
    mk("playback.play", tr("Play"), "play", QKeySequence(), [this] { playMedia(); });
    mk("playback.trim", tr("Trim"), "scissors", QKeySequence(), [this] { trimMedia(); });
    mk("playback.insertCaptions", tr("Insert Captions…"), "captions", QKeySequence(), [this] { insertCaptionsFromFile(); });
    mk("playback.removeCaptions", tr("Remove Captions"), "captions-off", QKeySequence(), [this] { removeCaptionsAsked(); });
    auto sync = [this] { refreshMedia(); };
    connect(m_ed, &Editor::selectionChanged, this, sync);
    connect(m_ed, &Editor::changed, this, sync);
    connect(m_ed, &Editor::pageChanged, this, sync);
    connect(m_ed, &Editor::documentReplaced, this, sync);
    connect(m_canvas->media(), &EditorMedia::playbackChanged, this, sync);
}

// The Playback tab shows while one movie or sound is selected, and Play says what it will do.
void DeckWindow::refreshMedia()
{
    const PictureItem *pic = selectedMedia(m_ed);
    if (m_ribbon) m_ribbon->setContextVisible(QStringLiteral("Media Tools"), pic != nullptr);
    act("playback.play")->setEnabled(pic != nullptr);
    act("playback.trim")->setEnabled(pic != nullptr);
    const bool kept = pic && pic->mediaKind == QLatin1String("video") && !pic->mediaId.isEmpty();
    act("playback.insertCaptions")->setEnabled(kept);
    act("playback.insertCaptions")->setToolTip(pic && pic->mediaKind == QLatin1String("video") && !kept
                                                   ? tr("Insert Captions: this video is linked from outside the presentation, and captions can only go with a video kept in it.")
                                                   : tr("Insert Captions: add captions to the video from a WebVTT file."));
    act("playback.removeCaptions")->setEnabled(pic && deck::hasCaptions(*pic));
    const MediaPlayback *pb = pic ? m_canvas->media()->playbackOf(pic->id) : nullptr;
    const bool playing = pb && pb->state() == MediaPlayback::State::Playing;
    QAction *play = act("playback.play");
    if (play->property("playing").toBool() != playing || play->icon().isNull()) {
        play->setProperty("playing", playing);
        play->setText(playing ? tr("Pause") : tr("Play"));
        play->setIcon(icon(playing ? "pause" : "play"));
    }
    act("playback.trim")->setText(pic && pic->mediaKind == QLatin1String("audio") ? tr("Trim Audio") : tr("Trim Video"));
}

void DeckWindow::insertMediaFromFile(const QString &kind)
{
    const bool video = kind == QLatin1String("video");
    const QString fallback = QStandardPaths::writableLocation(video ? QStandardPaths::MoviesLocation : QStandardPaths::MusicLocation);
    const QString dir = Settings::get().value(QStringLiteral("dirs/media"), fallback).toString();
    QStringList patterns;
    for (const QString &ext : deck::mediaExtensions(kind)) patterns << QStringLiteral("*.") + ext;
    const QString filter = (video ? tr("Video Files (%1)") : tr("Audio Files (%1)")).arg(patterns.join(QLatin1Char(' '))) + QStringLiteral(";;") + tr("All Files (*)");
    const QString path = QFileDialog::getOpenFileName(this, video ? tr("Insert Video") : tr("Insert Audio"), dir, filter);
    if (path.isEmpty()) return;
    Settings::get().setValue(QStringLiteral("dirs/media"), QFileInfo(path).absolutePath());
    insertMedia(path, kind);
}

// The file is put on the slide as a picture that plays it: kept in the presentation, with its first picture (a sound's is a
// speaker) and the timing that plays it in the click sequence. This is the one place a file is decoded for a person who
// chose it, to get that picture and how long it lasts.
bool DeckWindow::insertMedia(const QString &path, const QString &kind)
{
    const QString name = QFileInfo(path).fileName();
    const QString found = deck::mediaKindOfFile(path);
    const bool audio = (kind.isEmpty() ? found : kind) == QLatin1String("audio");
    const QString title = audio ? tr("Insert Audio") : tr("Insert Video");
    // It goes on a slide; before anything is read, say so if this isn't one.
    Document *d = m_ed->doc();
    const int page = m_ed->currentPage();
    if (!m_ed->masterView().isEmpty() || page < 0 || page >= d->pages.size()) {
        jp::plainInformation(this, title, tr("A movie or sound goes on a slide. Go to a slide (not a slide master or layout), and try again."));
        return false;
    }
    if (found.isEmpty() || (!kind.isEmpty() && found != kind)) {
        jp::plainWarning(this, title, tr("%1 isn't a %2 file that %3 can put on a slide.").arg(name, audio ? tr("sound") : tr("movie"), appInfo().name));
        return false;
    }
    const bool video = found == QLatin1String("video");
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        jp::plainWarning(this, title, tr("%1 can't open \"%2\".\n%3").arg(appInfo().name, name, f.errorString()));
        return false;
    }
    // What the file says its size is can't be trusted (a pipe or a device says 0), so what is read is counted.
    QByteArray bytes;
    if (!deck::readMediaBytes(f, kMaxMediaBytes, &bytes)) {
        jp::plainWarning(this, title, tr("%1 is too large to keep in a presentation (the most is 1 GB).").arg(name));
        return false;
    }
    f.close();
    if (!deck::mediaWouldFit(*d, bytes)) {
        jp::plainWarning(this, title, tr("%1 is too large to put in this presentation: with it, the file could not be opened again. All its pictures, movies, and sounds together may come to %2 GB.")
                                              .arg(name, QString::number(double(deck::mediaByteLimit()) / (1024.0 * 1024.0 * 1024.0), 'f', 1)));
        return false;
    }
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const MediaProbe probe = probeMedia(bytes, QFileInfo(path).suffix(), video);
    QGuiApplication::restoreOverrideCursor();
    if (!probe.error.isEmpty() && probe.duration <= 0 && probe.frame.isNull()) {
        jp::plainWarning(this, title, tr("%1 can't read \"%2\" as a %3, so it isn't put on the slide.").arg(appInfo().name, name, video ? tr("movie") : tr("sound")));
        return false;
    }
    m_ed->endTextEdit();
    m_ed->beginChange(title);
    auto pic = deck::newMediaPicture(*d, *d->pages[page], bytes, path, probe.frame, probe.duration);
    if (pic) m_ed->surfaceItems().push_back(pic);
    m_ed->endChange();
    if (!pic) return false;
    m_ed->select(pic->id);
    return true;
}

// The sound of an animation effect: a file the show can play, no larger than kMaxEffectSoundBytes, kept among the presentation's media (the same file twice is kept once).
bool DeckWindow::chooseEffectSound(deck::Anim *anim, const QString &given)
{
    const QString title = tr("Add Sound");
    QString path = given;
    if (path.isEmpty() && m_soundFilePicker) path = m_soundFilePicker();
    if (path.isEmpty()) {
        const QString dir = Settings::get().value(QStringLiteral("dirs/media"), QStandardPaths::writableLocation(QStandardPaths::MusicLocation)).toString();
        QStringList patterns;
        for (const QString &ext : deck::mediaExtensions(QStringLiteral("audio"))) patterns << QStringLiteral("*.") + ext;
        path = QFileDialog::getOpenFileName(this, title, dir, tr("Audio Files (%1)").arg(patterns.join(QLatin1Char(' '))) + QStringLiteral(";;") + tr("All Files (*)"));
        if (path.isEmpty()) return false;
        Settings::get().setValue(QStringLiteral("dirs/media"), QFileInfo(path).absolutePath());
    }
    const QString name = QFileInfo(path).fileName();
    if (deck::mediaKindOfFile(path) != QLatin1String("audio")) {
        jp::plainWarning(this, title, tr("%1 isn't a sound file that %2 can play.").arg(name, appInfo().name));
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        jp::plainWarning(this, title, tr("%1 can't open \"%2\".\n%3").arg(appInfo().name, name, f.errorString()));
        return false;
    }
    // What the file says its size is can't be trusted, so what is read is counted, and nothing past the most is kept.
    QByteArray bytes;
    if (!deck::readMediaBytes(f, deck::kMaxEffectSoundBytes, &bytes)) {
        jp::plainWarning(this, title, tr("%1 is too large for the sound of an effect (the most is %2 MB).").arg(name).arg(deck::kMaxEffectSoundBytes >> 20));
        return false;
    }
    f.close();
    Document *d = m_ed->doc();
    if (bytes.isEmpty() || !deck::looksLikeMediaFile(bytes)) {
        jp::plainWarning(this, title, tr("%1 can't read \"%2\" as a sound.").arg(appInfo().name, name));
        return false;
    }
    if (!deck::mediaWouldFit(*d, bytes)) {
        jp::plainWarning(this, title, tr("%1 is too large to put in this presentation: with it, the file could not be opened again. All its pictures, movies, and sounds together may come to %2 GB.")
                                          .arg(name, QString::number(double(deck::mediaByteLimit()) / (1024.0 * 1024.0 * 1024.0), 'f', 1)));
        return false;
    }
    const QString id = d->addMedia(bytes, deck::mediaTypeOfFile(path, QStringLiteral("audio")), QFileInfo(path).suffix());
    if (id.isEmpty()) return false;
    anim->sound = deck::SoundKind::File;
    anim->soundMedia = id;
    anim->soundName = name;
    return true;
}

// A change to how the selected movie or sound plays, as one step that undoes. The timing is rewritten only for what changed.
void DeckWindow::editMedia(const QString &label, const std::function<void(deck::MediaPlay &)> &change, qint64 fileLength)
{
    PictureItem *pic = selectedMedia(m_ed);
    if (!pic) return;
    Document *d = m_ed->doc();
    Page &slide = *d->pages[m_ed->currentPage()];
    const deck::MediaPlay before = deck::mediaPlayOf(slide, *pic);
    deck::MediaPlay play = before;
    change(play);
    play.shape = before.shape;
    play.video = before.video;
    if (play == before && before.shape > 0) return;
    const QString id = pic->id;
    m_ed->endTextEdit();
    m_ed->beginChange(label);
    // The Playback tab's changes find the picture again: the change may have copied the document.
    if (PictureItem *now = selectedMedia(m_ed)) deck::setMediaPlay(*d->pages[m_ed->currentPage()], *now, play, fileLength);
    m_ed->endChange();
    m_canvas->media()->refresh(id);
}

// The selected video, if it is one that takes captions.
static PictureItem *selectedVideo(Editor *ed)
{
    PictureItem *pic = selectedMedia(ed);
    return pic && pic->mediaKind == QLatin1String("video") ? pic : nullptr;
}

// A video the presentation keeps (the captions are written with it): one that is only linked from outside has no place for them.
static PictureItem *selectedKeptVideo(Editor *ed)
{
    PictureItem *pic = selectedVideo(ed);
    return pic && !pic->mediaId.isEmpty() ? pic : nullptr;
}

void DeckWindow::insertCaptionsFromFile()
{
    if (!selectedKeptVideo(m_ed)) return;
    const QString dir = Settings::get().value(QStringLiteral("dirs/captions"), Settings::get().value(QStringLiteral("dirs/media")).toString()).toString();
    const QString path = QFileDialog::getOpenFileName(this, tr("Insert Captions"), dir, tr("WebVTT Caption Files (*.vtt)") + QStringLiteral(";;") + tr("All Files (*)"));
    if (path.isEmpty()) return;
    Settings::get().setValue(QStringLiteral("dirs/captions"), QFileInfo(path).absolutePath());
    bool ok = false;
    const QString language = QInputDialog::getText(this, tr("Insert Captions"), tr("The language of these captions, as a code such as en, es, or pt-BR:"), QLineEdit::Normal,
                                                   QLocale().bcp47Name().section(QLatin1Char('-'), 0, 0), &ok)
                                 .trimmed();
    if (ok) insertCaptions(path, language);
}

// The file is read as WebVTT and kept in the presentation as the video's track for the language, in one step that undoes.
bool DeckWindow::insertCaptions(const QString &path, const QString &language)
{
    const QString title = tr("Insert Captions");
    const QString name = QFileInfo(path).fileName();
    if (const PictureItem *linked = selectedVideo(m_ed); linked && linked->mediaId.isEmpty()) {
        jp::plainInformation(this, title, tr("This video is linked from outside the presentation, and captions can only go with a video kept in it."));
        return false;
    }
    if (!selectedKeptVideo(m_ed)) {
        jp::plainInformation(this, title, tr("Captions go with a video. Select a video on a slide, and try again."));
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        jp::plainWarning(this, title, tr("%1 can't open \"%2\".\n%3").arg(appInfo().name, name, f.errorString()));
        return false;
    }
    QByteArray bytes;
    if (!deck::readMediaBytes(f, deck::kMaxCaptionFileBytes, &bytes)) {
        jp::plainWarning(this, title, tr("%1 is too large to be a caption file (the most is %2 MB).").arg(name).arg(deck::kMaxCaptionFileBytes / (1024 * 1024)));
        return false;
    }
    f.close();
    Document *d = m_ed->doc();
    if (!deck::mediaWouldFit(*d, bytes)) {
        jp::plainWarning(this, title, tr("%1 is too large to put in this presentation: with it, the file could not be opened again.").arg(name));
        return false;
    }
    // Tried on a copy of the video first, so that a file that is refused changes nothing, and Undo has nothing to undo.
    Document trial;
    PictureItem video = *selectedKeptVideo(m_ed);
    if (const QString why = deck::addCaptions(trial, video, bytes, language); !why.isEmpty()) {
        jp::plainWarning(this, title, tr("%1 can't be used as captions.\n%2").arg(name, why));
        return false;
    }
    m_ed->endTextEdit();
    m_ed->beginChange(title);
    QString why;
    if (PictureItem *now = selectedKeptVideo(m_ed)) why = deck::addCaptions(*m_ed->doc(), *now, bytes, language);
    m_ed->endChange();
    if (!why.isEmpty()) return false;
    refreshMedia();
    if (PictureItem *now = selectedVideo(m_ed)) m_canvas->media()->refresh(now->id);
    return true;
}

void DeckWindow::removeCaptionsAsked()
{
    const PictureItem *pic = selectedVideo(m_ed);
    if (!pic || !deck::hasCaptions(*pic)) return;
    QString language;
    if (pic->mediaCaptions.size() > 1) {
        QStringList choices;
        for (const PictureItem::Caption &c : pic->mediaCaptions) choices << c.language;
        const QString all = tr("All languages");
        choices << all;
        bool ok = false;
        const QString chosen = QInputDialog::getItem(this, tr("Remove Captions"), tr("Remove the captions in:"), choices, 0, false, &ok);
        if (!ok) return;
        if (chosen != all) language = chosen;
    }
    removeCaptions(language, language.isEmpty());
}

// The track for the language is taken out (all of them for an empty one), in one step that undoes. False when there was none to take.
bool DeckWindow::removeCaptions(const QString &language, bool all)
{
    const PictureItem *pic = selectedVideo(m_ed);
    if (!pic) return false;
    PictureItem probe = *pic;
    Document scratch;
    if (!(all ? deck::removeAllCaptions(scratch, probe) : deck::removeCaptions(scratch, probe, language))) return false;
    m_ed->endTextEdit();
    m_ed->beginChange(tr("Remove Captions"));
    if (PictureItem *now = selectedVideo(m_ed)) {
        if (all) deck::removeAllCaptions(*m_ed->doc(), *now);
        else deck::removeCaptions(*m_ed->doc(), *now, language);
    }
    m_ed->endChange();
    refreshMedia();
    if (PictureItem *now = selectedVideo(m_ed)) m_canvas->media()->refresh(now->id);
    return true;
}

void DeckWindow::playMedia()
{
    const PictureItem *pic = selectedMedia(m_ed);
    if (!pic) return;
    const MediaPlayback *pb = m_canvas->media()->playbackOf(pic->id);
    if (pb && pb->state() == MediaPlayback::State::Playing) m_canvas->media()->pause();
    else m_canvas->media()->play(pic->id);
    refreshMedia();
}

// How long the whole file lasts, in milliseconds, for the Trim box, without reading the file: the player knows when it has been asked to play
// it; else the timing says how long what is left after the trim lasts. 0 when neither does.
static qint64 knownMediaLength(const deck::MediaPlay &play, const MediaPlayback *pb)
{
    if (pb && pb->fileLength() > 0) return pb->fileLength();
    return deck::knownFileLength(play);
}

void DeckWindow::trimMedia()
{
    const PictureItem *pic = selectedMedia(m_ed);
    if (!pic) return;
    const deck::MediaPlay play = currentPlay(m_ed);
    const qint64 length = knownMediaLength(play, m_canvas->media()->playbackOf(pic->id));
    MediaTrimDialog dlg(pic->mediaKind == QLatin1String("audio") ? tr("Trim Audio") : tr("Trim Video"), length, play.trimStart, play.trimEnd, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const int start = dlg.cutStartMs(), end = dlg.cutEndMs();
    editMedia(tr("Trim"), [start, end](deck::MediaPlay &p) {
        p.trimStart = start;
        p.trimEnd = end;
    }, length);
}

// The Playback tab's boxes: each reads the selected movie or sound again whenever the selection or the slide changes.
void DeckWindow::addMediaParts(RibbonParts &parts)
{
    Editor *ed = m_ed;
    parts.colors[QStringLiteral("playback")] = QColor(0x2F, 0x7D, 0x4F);
    auto syncs = std::make_shared<QList<std::function<void()>>>();
    auto syncAll = [syncs] {
        for (const auto &fn : *syncs) fn();
    };
    connect(ed, &Editor::changed, this, syncAll);
    connect(ed, &Editor::selectionChanged, this, syncAll);
    connect(ed, &Editor::pageChanged, this, syncAll);
    connect(ed, &Editor::documentReplaced, this, syncAll);

    auto check = [this, ed, syncs](const char *name, const QString &text, const QString &tip, const std::function<bool(const deck::MediaPlay &)> &read,
                                   const std::function<void(deck::MediaPlay &, bool)> &write, bool videoOnly, bool soundOnly = false) {
        auto *box = new QCheckBox(text);
        box->setObjectName(QLatin1String(name));
        box->setToolTip(jp::plainToolTip(tip));
        connect(box, &QCheckBox::toggled, this, [this, write, text](bool on) {
            editMedia(text.isEmpty() ? tr("Media Options") : text, [write, on](deck::MediaPlay &p) { write(p, on); });
        });
        syncs->append([box, ed, read, videoOnly, soundOnly] {
            const QSignalBlocker block(box);
            const deck::MediaPlay p = currentPlay(ed);
            box->setChecked(read(p));
            box->setEnabled(selectedMedia(ed) && (!videoOnly || p.video) && (!soundOnly || !p.video));
        });
        syncs->last()();
        return box;
    };
    parts.widgets[QStringLiteral("mediaFullScreen")] = [check, this]() -> QWidget * {
        return check("mediaFullScreen", tr("Play Full Screen"), tr("Play Full Screen: in the slide show, the movie fills the screen while it plays."),
                     [](const deck::MediaPlay &p) { return p.fullScreen; }, [](deck::MediaPlay &p, bool on) { p.fullScreen = on; }, true);
    };
    parts.widgets[QStringLiteral("mediaHide")] = [check, this]() -> QWidget * {
        return check("mediaHide", tr("Hide While Not Playing"), tr("Hide While Not Playing: in the slide show, the picture shows only while the movie or sound plays."),
                     [](const deck::MediaPlay &p) { return p.hideWhenStopped; }, [](deck::MediaPlay &p, bool on) { p.hideWhenStopped = on; }, false);
    };
    parts.widgets[QStringLiteral("mediaLoop")] = [check, this]() -> QWidget * {
        return check("mediaLoop", tr("Loop until Stopped"), tr("Loop until Stopped: it plays again each time it ends, until it is stopped or the slide changes."),
                     [](const deck::MediaPlay &p) { return p.loop; }, [](deck::MediaPlay &p, bool on) { p.loop = on; }, false);
    };
    parts.widgets[QStringLiteral("mediaRewind")] = [check, this]() -> QWidget * {
        return check("mediaRewind", tr("Rewind after Playing"), tr("Rewind after Playing: when it ends, a movie goes back to its first picture."),
                     [](const deck::MediaPlay &p) { return p.rewind; }, [](deck::MediaPlay &p, bool on) { p.rewind = on; }, false);
    };
    // A sound goes on over the next slides (a movie is drawn only on its own slide, so the box is for sounds). The count a file gives stays while the box is checked; checked from none it is 999,
    // the number other programs write for "all the slides" (the file's count is an unsigned integer of the slides it plays over); unchecked, none.
    parts.widgets[QStringLiteral("mediaAcross")] = [check, this]() -> QWidget * {
        return check("mediaAcross", tr("Play Across Slides"), tr("Play Across Slides: in the slide show, the sound goes on playing when the slide changes."),
                     [](const deck::MediaPlay &p) { return p.acrossSlides > 1; }, [](deck::MediaPlay &p, bool on) { p.acrossSlides = !on ? 1 : p.acrossSlides > 1 ? p.acrossSlides : deck::kAcrossAllSlides; }, false, true);
    };
    parts.widgets[QStringLiteral("mediaVolume")] = [this, ed, syncs]() -> QWidget * {
        auto *box = new QComboBox();
        box->setObjectName(QStringLiteral("mediaVolume"));
        box->setAccessibleName(tr("Volume"));
        box->setToolTip(tr("Volume: how loud it plays."));
        // The values are the file's: thousandths of a percent; mute is -1.
        box->addItem(tr("Low"), deck::kVolumeLow);
        box->addItem(tr("Medium"), deck::kVolumeMedium);
        box->addItem(tr("High"), deck::kVolumeHigh);
        box->addItem(tr("Mute"), -1);
        connect(box, &QComboBox::activated, this, [this, box](int i) {
            const int v = box->itemData(i).toInt();
            editMedia(tr("Volume"), [v](deck::MediaPlay &p) {
                p.mute = v < 0;
                if (v >= 0) p.volume = v;
            });
        });
        syncs->append([box, ed] {
            const QSignalBlocker block(box);
            const deck::MediaPlay p = currentPlay(ed);
            box->setEnabled(selectedMedia(ed) != nullptr);
            int at = 3;
            if (!p.mute) at = p.volume <= (deck::kVolumeLow + deck::kVolumeMedium) / 2 ? 0 : p.volume <= (deck::kVolumeMedium + deck::kVolumeHigh) / 2 ? 1 : 2;
            box->setCurrentIndex(at);
        });
        syncs->last()();
        return box;
    };
    parts.widgets[QStringLiteral("mediaStart")] = [this, ed, syncs]() -> QWidget * {
        auto *box = new QComboBox();
        box->setObjectName(QStringLiteral("mediaStart"));
        box->setAccessibleName(tr("Start"));
        box->setToolTip(tr("Start: when it plays in the slide show, in the click sequence, by itself when its place in the animations comes, or when it is clicked on."));
        box->addItem(tr("In Click Sequence"), int(deck::MediaStart::ClickSequence));
        box->addItem(tr("Automatically"), int(deck::MediaStart::Automatically));
        box->addItem(tr("When Clicked On"), int(deck::MediaStart::WhenClickedOn));
        connect(box, &QComboBox::activated, this, [this, box](int i) {
            const auto start = deck::MediaStart(box->itemData(i).toInt());
            editMedia(tr("Start"), [start](deck::MediaPlay &p) { p.start = start; });
        });
        syncs->append([box, ed] {
            const QSignalBlocker block(box);
            box->setEnabled(selectedMedia(ed) != nullptr);
            box->setCurrentIndex(std::clamp(int(currentPlay(ed).start), 0, 2));
        });
        syncs->last()();
        return box;
    };
}

} // namespace jp
