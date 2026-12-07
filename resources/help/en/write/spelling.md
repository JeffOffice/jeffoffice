# Check your spelling
<!-- keywords: spelling, spell check, spell checker, misspelled, red line, wavy line, squiggle, suggestions, ignore, ignore all, add to dictionary, custom dictionary, dictionary, language, proofing, f7, review, check spelling as you type, uppercase, numbers, grammar, grammar check, style, blue line, dotted line, check grammar as you type -->

JeffWrite checks your spelling as you type. A word that is not in the dictionary gets a red wavy line under it. The check runs on your own computer, with no internet connection, and it knows 31 languages and regional forms.

## While you type

- A red wavy line means the dictionary does not have the word. The word may still be right. Names and new words are often missing. The names of the JeffOffice apps (JeffWrite, JeffPub, JeffDeck, JeffOffice, JeffCrunch, JeffDrive, JeffMail, and JeffBase) and LLC are never marked, in any language, with or without an 's.
- The word you are typing is left alone until you move on, so a half-typed word does not flicker.
- The lines show on the screen only. They never print, and they never go into a PDF.

To fix a word, **right-click** it. The menu shows these choices above the usual ones:

- Up to six **suggestions**, the best one first, in bold. Click one to put it in place of the word. It is one step, so **Ctrl+Z** takes it back.
- **Ignore All** leaves that word alone, wherever it appears, until you close JeffWrite.
- **Add to Dictionary** teaches JeffWrite the word for good. The word goes in a small file in your own JeffOffice folder, and every JeffOffice app uses it. To see or change your list of words, see Your own words, below.

If the dictionary has no suggestion, the menu says so.

## Step through the misspellings

Press **F7**, or click **Review > Spelling**. The Spelling pane opens on the right. It shows the first misspelled word after the caret, selected in your text, with the line it is in and a list of suggestions.

- **Change** puts the chosen suggestion in place of the word. Double-click a suggestion to do the same.
- **Change All** does that for every copy of the word in the places the pane goes to, listed below. It is one step, so **Ctrl+Z** takes back all of them, wherever they were. When it is done, the pane says how many words it changed and in how many places. The text, each text box, each note, and each header or footer count as one place each.
- **Ignore** passes this word by. Its red line stays.
- **Ignore All** and **Add to Dictionary** work as they do in the right-click menu.

The pane begins where the caret is: in the text, or in the text box, footnote, header, or footer you are editing. It goes through the text of the document first, tables included, then the text boxes, then the footnotes, then the headers and footers. When a word is in a text box, footnote, header, or footer, JeffWrite opens it for editing, as Find does, so you see the word where it is. A header or footer that no page shows is passed by, and **Change All** leaves it as it is too. From the caret it goes to the end of that place, then on through the others in this order, then continues from the top, up to the place where it began. **Change** is one step that undoes, and **Change All** looks in every place the pane goes to and is one step too. A word in an endnote can be ignored or added, but not changed. When no more are left, the pane says that the spelling check is complete. It goes on to grammar and style issues when the spelling is done (see Check grammar, below).

## Count the errors in the status bar

The status bar shows how many spelling and grammar errors the document has, such as **3 proofing errors**. Click it to select the next error after the caret. When you reach the last one, a click goes back to the first.

JeffWrite counts while you work, a little at a time, and checks again only the paragraphs you change. In a long document the count shows a plus, such as **120+ proofing errors**, until every paragraph has been checked. A word that both the spelling check and the grammar check mark is counted twice. Grammar errors are counted for the paragraphs the grammar check has already looked at, so that number can grow as you scroll. The count is hidden when spelling and grammar checking are both off.

## Your own words

Click **File > Options > Proofing > Custom Dictionary** to see and change your words. The dialog has two lists, each with a **Find** box to narrow it:

- **Added Words** are words you taught JeffWrite. They are accepted in every language.
- **Excluded Words** are words you want marked as misspelled even though a dictionary accepts them, such as a word you always mistype. They are marked wherever they appear, in any capitals, and are never offered as a suggestion. An excluded word is that exact word, not its other forms: excluding "house" does not mark "houses". Adding a word to your dictionary, from the pane, the right-click menu, or the dialog, takes it off the excluded list. **Ignore All** still works on an excluded word until you close the program.

Type a word and click **Add**, or select words and click **Remove**. A word is in one list at a time: adding it to one takes it out of the other. **Import** takes the words from a plain text file with one word a line, and **Export** writes the list as the same kind of file (UTF-8). A line with a space or a control character in it, or longer than 100 letters, is left out, and the dialog tells you how many. A list can be as long as 1 MB of text. Nothing changes until you click **OK**. The lists are yours, are the same in every JeffOffice app, and are never saved in a document.

## When AutoCorrect changes a word

When AutoCorrect changes a word as you type, a small **AutoCorrect Options** button appears below the caret. It has three choices. A screen reader says that there are choices when the button appears, and the button's description says how to open them. You can also press **Alt+Shift+F10** to open them. It is the command **AutoCorrect Options Menu**, so it is on the Keyboard page of the options with the other commands, and you can give it another key there.

- **Undo Automatic Correction** puts back the word as you typed it. It is one step, so **Redo** makes the change again.
- A choice that stops the change. It depends on what changed the word: **Stop Replacing** takes the entry off your replacement list, **Keep As Typed** adds a word with two capitals ("THursday") to the words that keep them, and **Stop Capitalizing** turns off the capital for names of days, the first letter of sentences, or the first letter of table cells everywhere, not only for this word, and says so (it is the same switch as in the AutoCorrect dialog). It also puts the word back as you typed it.
- **AutoCorrect Options...** opens the AutoCorrect dialog.

The **Math Symbols** tab of the AutoCorrect dialog has a switch, **Replace the names of math symbols as you type**, that is off until you turn it on. With it on, a backslash and a name, such as \alpha, becomes the symbol (α) when you type a space or a mark after it. The name must start a word, so a folder path such as C:\temp\pi stays as you typed it. The tab lists every name. When a name was replaced, the button's choice is **Stop Replacing Math Names**, which turns the switch off. JeffDeck and JeffPub change them too; JeffCrunch does not change anything in a cell.

The button goes away when you type, edit, or move the caret.

## Turn the red lines off or on

Click **Review > Check Spelling as You Type**. The same choice is in **File > Options > Proofing**, and it is the one choice all the JeffOffice apps use. There you can also choose to skip words in UPPERCASE and words with numbers in them, such as 3rd. Both are skipped at first.

## Check grammar as you type

JeffWrite also looks for clear grammar and style mistakes in text. An issue gets a blue dotted line under it. Spelling keeps its red wavy line, and a misspelled word is never marked as a grammar issue. These are the mistakes it looks for:

- a repeated word ("the the")
- "a" and "an" before the wrong sound ("an test", "a hour")
- a sentence that starts with a small letter after a period
- "its" and "it's", "their" and "there", "your" and "you're", "then" and "than", and "lose" and "loose", where the words around them make the mistake clear
- "could of" for "could have"
- two spaces in a row inside a sentence
- a space before a comma, a period, or another mark that belongs to the word before it
- no space after the end of a sentence
- "alot", and "everyday" for "every day" ("almost everyday")
- verbs that do not agree with the subject in clear cases ("she don't", "they was", "it have", "everyone are", "there is many reasons")
- the wrong form of a verb ("did went", "has went", "can't hardly", "don't have no")
- words that are mixed up ("who's car", "an affect on", "less people", "irregardless", "can't breath", "weather" for "whether", "chose" for "choose", "advise" for "advice")
- "between you and I", "Me and him went", "more better", and "these thing"
- a comma after the year of a date ("On June 5, 2020, we left"), a comma after a city and state ("in Austin, Texas, the heat"), and a hyphen in a compound before a noun ("a well-known author")
- a small "i" for the word "I", and the days and months in small letters

It would rather miss a mistake than mark text that is right, so a sentence with no blue line is not a promise that it is correct.

Right-click the issue. The menu shows what is wrong, then one or more suggestions. Click a suggestion to put it in the text, and press Ctrl+Z to take it back. **Ignore This Issue** removes the line from this one place, until you close JeffWrite. The same words somewhere else keep their line, and editing elsewhere in the paragraph does not bring it back. **Ignore All** removes the line from every issue with this message on these words.

The check runs on your own computer, with no internet connection, in the background: typing is never held up, and a paragraph is checked a moment after you stop typing in it. A paragraph is checked as far as its first 100,000 characters. A document that takes more checking than the limit stops being checked, and the status bar tells you once; spelling goes on working.

**Which languages are checked.** Grammar is checked in English only, in every regional kind (American, British, Canadian, Australian, and the rest). Text in any other language is checked for spelling only, and gets no grammar marks. A paragraph is checked as the language it is marked as, and text with no language is checked as English. In a paragraph with more than one language, only the English is checked and the rest is skipped. Text that a file marks "do not check" is skipped too, and so are words a tracked change deleted, hidden text, and the results of fields (such as page numbers). Grammar is checked in the text of the document, and not yet in tables, headers, footers, or notes.

To turn it off, click **Review > Check Grammar as You Type**. The same choice is in **File > Options > Proofing**. It is one choice for all the JeffOffice apps, and it is the same in every window. The Spelling pane (F7) goes through the grammar issues after the spelling, when this is on.

**Choose what it looks for.** Click **File > Options > Proofing > Grammar settings** to pick the kinds of issues: **Grammar** (verbs that do not agree, the wrong form of a verb, "a" and "an"), **Punctuation** (extra or missing spaces, commas, and hyphens), **Capitalization**, **Mixed-up words** (words that sound alike), **Repetition**, and **Style**. **Style** is off until you turn it on. It suggests, and it is not about mistakes: sentences of more than 40 words, the passive voice, three sentences in a row that begin with the same word, and wordy phrases ("in order to", "due to the fact that"). The choice is kept when you click **OK** in Options. It applies at once to the blue lines and to the Spelling pane (F7) in the open windows of this app, and to the other JeffOffice apps the next time they start.

**What it catches.** Slips that have one clear fix, each with the fix as a suggestion you can accept in one click. A word that needs an apostrophe ("dont", "isnt", "Im", "I cant"). Words that are mixed up ("it's" and "its" before or after a noun or a verb, "your" and "you're", "their" and "they're", "It is to hot" for "too hot", "apart of" for "a part of"). A verb that does not agree or is the wrong form ("He do not know", "There was two cars", "I seen it", "could of" and "couldn't of" for "could have", "suppose to"). A number before a singular noun ("two book"). A saying with a word wrong ("bare with me", "wreck havoc"). Words run together ("eventhough", "infront"). A sentence that asks a question but ends with a period ("What do you want."), a small letter after a question mark or an exclamation mark, and a word repeated across a line break. With **Style** turned on, it also suggests "anyway" for "anyways" and "regarding" for "in regards to". It flags only clear-cut cases, so it misses many mistakes, and it can be wrong: when a suggestion is not right for your sentence, choose Ignore This Issue. It does not check the harder cases, such as a verb far from its subject.

## Languages

JeffWrite checks each piece of text in its own language. A file can say what language its text is in, down to a single word, and JeffWrite reads that. Text that says nothing is checked in the document's own language. The file gives that language for the whole document, and a new document uses American English.

Text in a language that JeffWrite has no dictionary for is not checked. Neither is text that is marked "do not check spelling".

**Set the language yourself.** Select the text and click **Review > Language > Set Proofing Language…** (or click the language in the status bar). Choose a language, then click **OK**. Select **Do not check spelling** to leave names or codes unchecked. A .docx file keeps the language and the mark with the text.

**Let JeffWrite find it as you type.** When you pause after typing sentences in another language than the document's, for example French sentences in an English document, JeffWrite marks those sentences as that language, and the status bar says so for a few seconds and then shows the language at the caret. Sentences you wrote before them in the document's language are not changed. Click **Undo** if it guessed wrong: the paragraph is then left alone for as long as the document is open. It only looks at text that has no language of its own, so text you marked, or that is marked "do not check spelling", is never changed. A new paragraph you start with Enter is in the document's language, and if you go back to the document's language after the marked sentences, the mark comes off what you type. It does nothing while Track Changes is on, and it never changes English (United States) to English (United Kingdom) or the other way round. It uses only the dictionaries that come with JeffWrite, and nothing is sent anywhere. It needs about six different words to decide. The language is not saved in an .rtf file, and saving in that format tells you so. To turn it off, clear **Detect the language as you type** in **File > Options > Advanced**.

The 31 dictionaries are English (American, British, Canadian, and Australian), Spanish (21 regions, including Mexico and Spain), French, German, Italian, Dutch, and Portuguese (Brazil and Portugal).

## What is not checked yet

Red lines show in the text, in the cells of tables, and in a header, footer, or footnote while you edit it. They do not show in text boxes yet, but the Spelling pane goes through them.

## Related

- [Welcome to JeffWrite](start)
- [Print](print)
