# Notes, comments, and links
<!-- keywords: remove hyperlinks, remove link look, move note, size note, resize note, note box, reset note size, keyboard, language, proofing language, set language, do not check spelling, translate, translation, libretranslate, comments pane, new comment, reply, resolve, reopen, thread, previous comment, next comment, show comments, convert notes to comments, convert comments to notes, spelling, spell check, misspelled, F7, ignore all, change all, add to dictionary, thesaurus, synonyms, word list, note, notes, comment, comments, hover, red mark, corner, new note, edit note, delete note, show note, hide note, show all notes, link, links, hyperlink, address, web page, e-mail, place in this workbook, Ctrl+K, Ctrl+click, screen tip, open link, remove link, conversation, workbook statistics, count, cells, formulas, charts, pivot tables, accessibility, alt text, merged cells, recent files -->

## Notes

A **note** is a few words kept with a cell. A cell that has one shows a small red mark in its upper-right corner. Rest the pointer on the cell, and the note appears beside it; move the pointer away, and it goes.

To put a note on a cell, select it and use **Review > New Note** (or press **Shift+F2**). Type the words and click **OK**. On a cell that has a note the same command reads **Edit Note**. Emptying the words takes the note away.

- **Delete Note** takes away the notes on the selected cells.
- **Show or Hide Note** keeps the note of the selected cells on the sheet all the time, in a box beside each cell, or puts it away again.
- **Show Every Note** does the same for every note on the sheet; the same button then reads **Hide Every Note**.
- **Previous Note** and **Next Note** go from one cell with a note to the next.
- **Move or Size Note** moves or sizes the box of a shown note with the keys. Select the cell, and use the command (**Review > Notes**, or right-click the cell). Then the **arrow keys** move the box by 10 pixels, **Shift with an arrow** makes it wider, narrower, taller, or shorter by 10 pixels, and **Ctrl** (**Option** on a Mac) makes the steps 1 pixel; chords with Alt or Meta (or Command on a Mac) do nothing meanwhile, and any other command, a change of sheet, an Undo, or a Redo gives the box up. **Enter** keeps the box where it is, as one step you can undo, and **Escape** gives it up. A screen reader says the box's place after each key, in pixels at 100% zoom (how far across and down from the cell's top left corner, and how wide and high the box is), and says it when you let go of a key you held down, not at each repeat; it also says when the box is kept or given up. A box is at most 640 pixels wide and 480 high and begins within 1,000 pixels of its cell, as when you drag it. Dragging the box and its eight handles with the pointer does the same.
- **Reset Note Size** puts the box of the note back to the default: beside the cell, as large as its words need.

Each of these is one step you can undo. A note goes with its cell when rows or columns are inserted or deleted, and when cells are sorted. **Clear All** takes the notes and the comments off the cells it clears.

A cell can also hold a conversation of **comments**, with replies. See the next part.

Notes can be saved in an .xlsx workbook, an .ods workbook, and an .xls workbook. A workbook opened from an .ods file or an .xls file has its notes shown, and you can add, change, move, and delete them as in an .xlsx workbook. The date of an .ods note is not kept when JeffCrunch saves. A conversation of comments saved as an .ods or .xls file becomes a plain note with its words, and stays a plain note when that file is opened. An .xls file holds a box's distance into a cell in a fixed size, so a box that sits far into a wide cell can move a little. A workbook opened from a text file does not take notes.

## Comments

A **comment** is like a note, but it starts a **thread**: people can reply to it, and one of them can mark the thread **resolved** when the question is answered. Each comment shows who wrote it and when. A cell with a thread has the same red mark as a cell with a note. Rest the pointer on the cell to read the whole thread, with each reply set in under the comment it answers. A thread that is resolved starts with the word **Resolved**.

On the **Review** tab, in the **Comments** group:

- **New Comment** (**Ctrl+Shift+F2**) starts a thread on the selected cell. Type the words and click **OK**. It works on a cell that has no note and no comments.
- **Reply** adds your words to the thread on the selected cell.
- **Resolve Thread** marks the thread as done. The same button then reads **Reopen Thread**, which opens it again.
- **Delete Comment** takes away the threads on the selected cells.
- **Previous Comment** and **Next Comment** go from one cell with a thread to the next.
- **Show Comments** opens the **Comments** pane beside the sheet. It lists every thread on the sheet as a card: the cell, each comment with its author and time, and the buttons **Reply**, **Resolve** or **Reopen**, and **Delete**. **Go To** moves to the cell. The pane follows every change, and Undo too.
- **Convert Notes to Comments** turns every plain note on the sheet into a thread of one comment. **Convert Comments to Notes** turns every thread back into a note. A note has no replies, so the comments of a thread become one note with all their words, and JeffCrunch asks before it does that to a thread that has replies.

Each of these is one step you can undo.

Programs that cannot show threads show a plain note in their place. JeffCrunch keeps that note, with the words of the thread, each time it saves. Threads, replies, and the people who wrote them stay as they were when you save and open the workbook again. A thread with more than 500 comments is shown and kept, but JeffCrunch does not add to it or change it.

Comments are saved in an .xlsx workbook. A workbook opened from an older kind of file, or from a text file, keeps its comments only after you save it as an .xlsx workbook.

## Links

A **link** sends you somewhere when you follow it: to a web page, to a file, to an e-mail address, or to a place in this workbook (a cell, cells, or a name).

To put a link on a cell, select it and use **Insert > Link** (or press **Ctrl+K**). Choose where it goes, type the address or the place (or pick one of the files you opened lately from **Or a recent file**), and, if you like, the words the cell should show and a **screen tip**. On a cell that has a link the same command reads **Edit Link**. **Remove Link** takes the links off the selected cells. **Remove Hyperlinks** (in the **Clear** menu on the Home tab, and in the right-click menu of a cell with a link) takes the links off and also the look a link gives its cell, its blue colour and underline, so it no longer shows as a link. Everything else about the cell stays: its fill, number format, borders, alignment, and its own font. A cell that you made blue and underlined by hand, without the Hyperlink style, keeps that look. Both are one step you can undo, and a protected sheet that does not allow links refuses them. The links and the look are saved with the workbook, in every form that has links.

Rest the pointer on a cell with a link to see where it goes. To follow it, hold **Ctrl** and click the cell, or select the cell and use **Open Link** from the right-click menu. A plain click only selects the cell.

JeffCrunch never opens anything by itself. A web page or an e-mail address opens in your usual program when you follow its link. A link to a file, or to another kind of address, asks you first. A link that would run a script is never opened.

A link goes with its cell when rows or columns are inserted or deleted, and when cells are sorted, and it is saved with the workbook.

## Workbook Statistics

**Workbook Statistics** (**Review** tab) counts what the workbook holds: how many **Sheets** it has, how many **Cells with data** (cells that hold a number, text, or a formula), how many **Formulas**, how many **Charts**, and how many **Pivot tables**. Sheets you deleted are not counted. The same numbers are on the **Info** page of the File tab.

## Spelling

**Spelling** (**Review** tab, or **F7**) checks the words in your text cells, one wrong word at a time. If you have selected more than one cell, it checks only those cells. Otherwise it checks the whole sheet. It does not look at formulas, numbers, or dates.

The window shows the word that is not in the dictionary, a box named **Change to** with the best guess, and a list of other suggestions. Pick a suggestion or type your own, and then choose:

- **Change** puts the new word in place of the wrong one in that cell. Each change is one step you can undo.
- **Change All** puts it in place of the same word in every cell being checked, as one step you can undo.
- **Ignore** leaves the word as it is this time. **Ignore All** leaves it as it is everywhere until you close JeffCrunch.
- **Add** puts the word in your own dictionary, so it is never marked again. Your dictionary is shared with the other JeffOffice apps.

**File > Options > Proofing** decides whether words in capital letters and words with numbers in them are checked. JeffCrunch checks in the language it is shown in, if it has a dictionary for it, and in American English if not.

While you type in a cell, a word that is not in the dictionary gets a red wavy line under it. Right-click the word to pick a correction, or to choose **Ignore All** or **Add to Dictionary**. The cells in the grid are not underlined, and an entry that starts with an equals sign is never checked. To see, edit, import, or export your list of added words, and to list words that are always marked as misspelled, click **File > Options > Proofing > Custom Dictionary**. Your lists are the same in every JeffOffice app.

## Set the language of some cells

Spelling checks each cell in its own language. To change it, select the cells and click **Set Proofing Language** in the **Language** group of the **Review** tab. Pick the language in the list, then click **OK**. A cell you have not marked is checked in the language of the whole workbook, if you set one, and otherwise in the language set in **File > Options**.

To set the language of the whole workbook at once, select **Use for the whole workbook** in that box before you click **OK**. A cell that has a language of its own keeps it. **Undo** takes the choice back. **Do not check spelling** is not offered with it, because that mark is for the selected cells.

An OpenDocument spreadsheet (.ods) keeps the language of each cell and of the workbook. A .xlsx workbook keeps them too, in a place that other programs ignore. An .xls file has no place for them, and a .csv file holds no formats, so a copy in either of those does not keep the language. The save question and **Check Compatibility** tell you so.

## Do not check some cells

Some text is not meant to be checked: a code, a name, or a line in a made-up language. Select the cells and click **Do Not Check Spelling** in the **Language** group. **Spelling** and the red wavy lines in the cell skip them. Click it again to check the cells once more. An .ods file and a .xlsx workbook keep this mark. An .xls file does not.

## Translate text

1. Select the cells, or select some of the words you are typing in a cell. The text of the selected cells is sent one row to a line.
2. Click **Translate** in the **Language** group.
3. Choose the language to translate into.
4. Click **OK**.

Your web browser then opens a translation service called LibreTranslate, with your text in it. Nothing is sent until you click **OK**. You can change the address of the service in the box, for example to one that you run yourself. Only secure web addresses (https) are used, and http addresses for this computer. At most 5,000 letters are sent.

## Thesaurus

**Thesaurus** (**Review** tab, or **Shift+F7**) finds words that mean nearly the same as a word in a cell. It looks up the first word of the text in the cell you are on. Type another word in **Look up** and press **Enter** to look up that one instead. Pick a word in the list and click **Replace**, or double-click it. The word in the cell is replaced, and a capital first letter stays a capital. **Look Up** looks up the word you picked, to follow a chain of meanings. The word list works in English.

## Check Accessibility

**Check Accessibility** (**Review** tab) opens a small window that lists what in the workbook is hard for some readers to use, or for a screen reader (a program that reads the screen aloud) to say. Each line starts with **Error**, **Warning**, or **Tip**. Click a line to go to the cell.

It looks for:

- A chart or picture with no **alt text** (the words that say what it shows). This is an error.
- A table with no header row, so its columns have no names. This is an error.
- **Merged cells**, which are hard to move through with the keyboard. This is a warning.
- Text that is hard to read against the colour behind it, such as pale grey text on white. JeffCrunch measures how much the text stands out from the fill. Small text needs a ratio of at least 4.5 to 1, and large text (18 points, or bold 14 points) needs 3 to 1. It names the first cell with each combination of font and fill. This is a warning.
- A sheet that still has the name it was given, such as Sheet1. This is a tip.

Press **Check Again** after you make changes.
