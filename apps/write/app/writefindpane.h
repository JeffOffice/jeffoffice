#pragma once
// The Find and Replace pane, on the right of the window (Home > Editing, Ctrl+F and Ctrl+H). Find Next looks in the text of the document from
// the end of the selection, round to the start again, and shows each match selected, scrolling the pages to it. Replace swaps the match that
// is shown and goes to the next. Replace All swaps every one as a single step that undoes, and says how many there were. Hidden text is not
// searched, a bookmark or a field's code between two words does not part them (the search is of the characters that show, and a swap leaves those pieces where
// they are), and the search is made by the code of libs/page that JeffDeck's pane uses (app/findreplace.h), given JeffWrite's one story.

#include "app/findreplace.h"
#include "app/pageview.h"
#include "core/findops.h"

#include <QPair>
#include <QHash>
#include <QRegularExpression>
#include <QPointer>
#include <QTextDocument>
#include <QVector>
#include <QWidget>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QTimer;
class QToolButton;

namespace jp {

class StoryWords;
class WriteWindow;

class WriteFindPane : public QWidget {
    Q_OBJECT
public:
    explicit WriteFindPane(WriteWindow *win, QWidget *parent = nullptr);
    ~WriteFindPane() override;
    // Puts the cursor in Find what, with what is there selected (Find and Replace both start there).
    void focusFind();
    // False, with the reason in status(), when there is no such text.
    // Which way Find Next goes from the caret: down the document, up it, or all the way round.
    enum class Direction { Down, Up, All };
    bool findNext();
    QComboBox *direction() const { return m_direction; }
    void replaceOne();
    void replaceAll();
    QString status() const;
    // How many places the search text is found in the document now (at most kMostMatches), and where: ranges of the story. The count and the yellow bands on the pages follow the text of
    // the box, the two choices, and the document as they change.
    // (The words of text boxes and shapes are counted with the text's.)
    int matchCount() const { return m_matches.size() + m_boxMatches; }
    // The bands stay on the pages when the pane is closed (Read Mode closes it too) until the person clears them or edits the document.
    bool keepsHighlights() const { return m_kept; }
    void clearHighlights();
    // The window was given another document: the bands, the kept state, and what was watched in the old one end.
    void documentReplaced();
    // How many times a story has been searched for a match (a count for tests of the work a search up does).
    int scansMade() const { return m_scans; }
    // How many times the words of a text box have been read from the document for the search (for tests of the work a change does: one box read again, not all of them).
    int boxReads() const { return m_boxReads; }
    // How many times the count has been made again (for tests that wait for a refresh to have come).
    int refreshesRun() const { return m_refreshesRun; }
    static constexpr int kMostMatches = 20000;
Q_SIGNALS:
    void highlightsKeptChanged(bool kept);
public:
    static constexpr int kMostClipboardReplaced = 50000000;   // (characters: the clipboard's text, and in Replace All its length times the matches; real documents hold under a million, and a paste of this much is already refused)
    static constexpr int kMostBoxesSearched = 5000;   // (the text boxes Find looks in: real documents have a few dozen; past this the status says the rest were not searched)
    static constexpr int kMostBoxesChanged = 500;   // (the text boxes one Replace All changes: past that the person is told to run it again)
    QLineEdit *findBox() const { return m_find; }
    QLineEdit *replaceBox() const { return m_replace; }
    QCheckBox *matchCase() const { return m_case; }
    QCheckBox *wholeWords() const { return m_whole; }
    QCheckBox *useWildcards() const { return m_wild; }
    // Find by regular expression (core/findops.h regexPattern); it and wildcards are two ways to read the box, so one is on at a time.
    QCheckBox *useRegex() const { return m_regex; }
    // For tests: told how many units of work a regular-expression search has done (paragraphs ended, and calls of the engine in a long text; on the search's own thread); false stops it there.
    void setScanHook(std::function<bool(int)> hook) { m_scanHook = std::move(hook); }
    // For tests: called on the window's thread just after a search has been started on a thread of its own (the text is not to be changed by it: that is what the test checks).
    void setSearchStartedHook(std::function<void()> hook) { m_startedHook = std::move(hook); }
    // Whether a search is under way on a thread of its own (Find Next, the count, and Replace All wait for it, and the text may not be edited meanwhile), and the flag that stops it (null when none).
    bool searchRunning() const { return bool(m_job); }
    std::shared_ptr<std::atomic<bool>> searchCancelFlag() const;
    // Stops a search that is under way, waits for its thread to end, and drops what it found. Nothing is changed.
    void cancelSearch(bool restoreInput = true);
    // The panes that are alive, and the one step the program's end runs for all of them (added when the first pane is made, never again): it stops each pane's search. For tests: how many panes are
    // alive, how many steps were added, and the stop itself.
    static int livePaneCount();
    static int shutdownStepsAdded();
    static void cancelAllSearches();
    // Advanced Find: words that sound like the one typed, every form of it, and letters found with punctuation or spaces between them that the box leaves out.
    QCheckBox *soundsLike() const { return m_sounds; }
    QCheckBox *wordForms() const { return m_forms; }
    QCheckBox *ignorePunctuation() const { return m_ignorePunct; }
    QCheckBox *ignoreSpaces() const { return m_ignoreSpace; }
    // Find by format: what the found text must be (bold, a font, a paragraph style, and so on). With nothing in Find what, every stretch of text that has the format is a match.
    void setFormatFilter(const write::FormatFilter &filter);
    const write::FormatFilter &formatFilter() const { return m_format; }
    QToolButton *specialButton() const { return m_special; }
    QToolButton *replaceSpecialButton() const { return m_replaceSpecial; }
    QToolButton *formatButton() const { return m_formatButton; }
    // Where the words are that the search finds in the story of a header, a footer, or a note (positions in that story); what the pages draw as bands there.
    QVector<QPair<int, int>> matchesInSideStory(const QTextDocument *story);

private:
    QTextDocument::FindFlags flags() const;
    void refreshMatches();
    // The first match of the search at or after a place of the words, as the search sees it (a pattern, or the plain words); null when there is none. `error` says what is wrong with a pattern.
    QTextCursor matchFrom(int from, QString *error = nullptr);
    QTextCursor matchIn(StoryWords *text, int from, QString *error);
    QTextCursor rawMatchIn(StoryWords *text, int from, QString *error);
    bool searching() const;
    bool codesTyped() const;
    QString patternText() const;
    write::AdvancedFind advancedOptions() const;
    void syncChoices();
    void updateFormatLabel();
    QRegularExpressionMatch groupsOf(const QTextCursor &match, StoryWords *text);
    // Regular expressions: the first match at or after a place (its groups are in m_lastGroups); searches are made in batches that the next ask for the place after the last match is answered from. A text that is not
    // short is searched on a thread of its own, with a box that can cancel it: the ask is then not answered now (m_wait is set), and what asked is made again when the search is done (m_retry).
    QTextCursor regexMatchIn(StoryWords *text, int from, QString *error);
    QStringList regexGroupsOf(const QTextCursor &match, StoryWords *text);
    struct Job;
    struct RegexMemo {
        QString held, query;
        bool matchCase = false, done = false;
        int from = 0, revision = -1;
        QVector<write::RegexHit> hits;   // one after the other, as a search that goes on from the end of each finds them, starting from `from`
    };
    bool startScan(StoryWords *text, const QString &plain, const write::FindPattern &pattern, int from, int most, bool fresh);
    void showBusyBox();
    void jobDone(quint64 id);
    void endJob(Job &job, bool restoreInput);
    QString searchSignature() const;
    void waitThen(const std::function<void()> &again, bool againWhenStale = false, bool replaces = false);
    static int nextPlace(const QTextCursor &match, int at);
    void setKept(bool kept);
    void hideEvent(QHideEvent *e) override;
    void showEvent(QShowEvent *e) override;
    // The story's words as they are now (made again when the story has changed), and the search's way to them.
    StoryWords *storyWords();
    FindWords words();
    FindWords wordsOf(StoryWords *text);
    StoryWords *sideWords(const QTextDocument *story);
    StoryWords *wordsOfStory(const QTextDocument *story);
    bool searchStory(QTextDocument *story, int from, QTextCursor *found, QString *problem);
    // The text boxes and shapes of the text that hold words, in the order of the text, each with its words as the editor takes them (made once for each state of the text, and kept).
    struct BoxWords {
        int position = 0;                  // the drawing's place in its story
        QTextDocument *owner = nullptr;    // the header or footer the box is in; none for the text
        std::unique_ptr<QTextDocument> story;
        QVector<int> starts;               // where the matches of the search begin (made by the count)
        quint64 made = 0, countedMade = 0;  // which reading of the words this is, and which one `starts` was made from
        QString countedKey;
    };
    const std::vector<BoxWords> &boxStories();
    void dropBoxStories();
    void countBoxMatches();
    QVector<QTextDocument *> headersAndFooters();
    // The words of the box the editor shows are those of the editor (what is typed is searched at once); the box is read again only when they have changed.
    void syncOpenBox();
    // Whether the boxes held are those of the text now (nothing edited since), and, after the one box a change was made to, the reading of that box made again instead of all of them.
    bool boxesAreCurrent();
    void boxesNowCurrent();
    void readBoxAgain(QTextDocument *owner, int position);
    void collectBoxes(QTextDocument *owner, QTextDocument *story);
    // The note under the count that says what a search of text boxes does not reach.
    QString notSearchedNote() const;
    QString withNotes(const QString &text) const;
    QString stepKey(int total) const;
    bool leaveBox();
    // Replace in the text box of a header or footer whose match is shown: true when Replace stops there (and has said why), false when it goes on to the next match.
    bool replaceInShownHeaderBox();
    // The swap of one match in one box's words (the box is in `owner`, a header or footer, or in the text when that is null): 0 done, 1 stopped (the status says why), -1 the words are not a match.
    int swapInBox(QTextDocument *owner, int position, int start, int end, bool verify, int *length);
    bool headerBoxShown() const;
    // Replace in the text box whose words are being edited: true when Replace stops there (and has said why), false when it goes on to the next match.
    bool replaceInOpenBox();
    QString whereIs(QTextDocument *story, int page);
    QVector<QTextDocument *> sideStories();
    bool lastMatchBefore(QTextDocument *story, int before, QTextCursor *found, QString *problem);
    // What a Replace All found in one story, to be swapped when every story has been searched.
    struct Plan {
        QTextDocument *story = nullptr;
        StoryWords *text = nullptr;
        FindWords w;
        QString plain;
        write::FindPattern pattern;
        QVector<QTextCursor> found;
        QVector<QStringList> groups;
        int kept = 0;   // matches left as they are because they are in content that can't be edited
        int held = 0;   // matches left as they are because they are in text a protection for forms holds
        QVector<bool> open;   // (with that protection: which sections it leaves out)
    };
    bool refusedReplace();
    bool inParts() const;
    bool heldByParts(QTextDocument *story, int a, int z) const;
    bool readClipboardForReplace();
    const QString *clipPtr() const { return m_clipOn ? &m_clipText : nullptr; }
    bool heldByProtection(const Plan &plan, int from, int to) const;
    bool planStory(QTextDocument *story, QString *problem, StoryWords *given, Plan *plan);
    int applyPlan(const Plan &plan);
    int replaceInStory(QTextDocument *story, QString *problem, StoryWords *given = nullptr, bool onlyLook = false);
    int replaceInTextBoxes(QString *problem, int *tooLarge, bool onlyLook = false);
    int replaceInBoxesOf(QTextDocument *owner, QString *problem, int *tooLarge, bool onlyLook, int *boxes);
    bool m_boxesStopped = false;
    bool isMatchAt(StoryWords *text, int from, int to);
    bool selectionIsMatch();
    static bool holdsMark(const QString &plain, int from, int to);
    static bool holdsMark(const QString &plain, const QTextCursor &match);
    WriteWindow *m_win;
    int m_scans = 0, m_refreshesRun = 0, m_boxReads = 0;
    std::vector<BoxWords> m_boxStories;
    QPointer<QTextDocument> m_boxesOf;
    QVector<QPair<const QTextDocument *, int>> m_boxSides;   // the headers and footers the boxes were read from, and their revisions then
    int m_boxesRevision = -1, m_boxMatches = 0, m_formatSerial = 0, m_notSearched = 0;
    quint64 m_boxSerial = 0;
    // The editor of a box whose words were last read into the boxes held: its document, the box, and the document's revision then.
    QPointer<QTextDocument> m_editorSeen, m_editorWatched;
    int m_editorSeenAt = -1, m_editorSeenRevision = -1;
    // The match shown in a text box of a header or footer (the box is selected there, since its words can't be opened for typing).
    struct HeaderBoxMatch {
        QPointer<QTextDocument> owner;
        int position = -1, from = 0, to = 0;
    } m_headerBox;
    // What the status says while Find Next steps ("Match i of N"): kept through the counts made again for the same text and search.
    int m_stepIndex = 0;
    QString m_stepKey;
    bool m_boxesCut = false;   // (more boxes than kMostBoxesSearched: the rest are not searched)
    QString m_boxCountKey;
    bool m_kept = false;   // the pane is closed and its bands are still shown
    QString m_replaceDone;   // what Replace All said: the count of matches made again for the changed text leaves it until the person does something
    bool m_keepNotice = false;   // the status says a search was cancelled or stopped: a count made again for no act of the person leaves it
    std::unique_ptr<StoryWords> m_text;
    QLineEdit *m_find, *m_replace;
    QComboBox *m_direction = nullptr;
    QCheckBox *m_case, *m_whole, *m_wild, *m_regex, *m_sounds, *m_forms, *m_ignorePunct, *m_ignoreSpace;
    QToolButton *m_special = nullptr, *m_replaceSpecial = nullptr, *m_formatButton = nullptr;
    QString m_clipText;   // the clipboard's text, read once as a Replace starts, for ^c
    bool m_clipOn = false;
    std::shared_ptr<write::PageView::ReplaceFill> m_fill;   // what Paste would put in for ^c, read once with the words: set only when Replace with is just ^c and the clipboard holds more than plain words
    bool m_fillOnly = false;
    QLabel *m_formatLabel = nullptr;
    write::FormatFilter m_format;
    struct Side {
        std::shared_ptr<StoryWords> words;
        int revision = -1, generation = -1;
        QVector<QPair<int, int>> ranges;
    };
    QHash<const QTextDocument *, Side> m_side;
    int m_generation = 0;
    QLabel *m_status;
    QVector<QPair<int, int>> m_matches;
    QTimer *m_refresh = nullptr;
    QPointer<QTextDocument> m_watched;
    QHash<const QTextDocument *, RegexMemo> m_memos;   // the searches of the stories that are long enough to be searched on a thread (kept, so that what asks again is answered)
    RegexMemo m_smallMemo;                              // the search of any short story
    QStringList m_lastGroups;
    std::function<bool(int)> m_scanHook;
    std::function<void()> m_startedHook;
    std::unique_ptr<Job> m_job;
    std::function<void()> m_retry;
    bool m_retryWhenStale = false, m_retryReplaces = false;
    bool m_wait = false, m_inlineScans = false;
    int m_retries = 0;
    quint64 m_jobIds = 0;
    bool m_inRetry = false;
    QTimer *m_busyTimer = nullptr;
    // Where an empty match was last shown or put words in (the story, the place, and the story's revision): an ask from that place goes on one character, not to the same place again.
    struct EmptyAt {
        const QTextDocument *story = nullptr;
        int pos = -1, revision = -1, box = -1;   // (box: the position of the text box the place is in, when it is)
    } m_emptyAt;
};

} // namespace jp
