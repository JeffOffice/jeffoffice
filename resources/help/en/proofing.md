# Spelling, thesaurus, research, and hyphenation
<!-- keywords: spell check, spelling, spellcheck, thesaurus, synonyms, research, dictionary, proofing language, hyphenation, hyphenate, translate, autocorrect, misspelled, red squiggle, language, grammar, grammar check, style, blue line, dotted line, check grammar as you type -->

The **Review** tab has tools that help you get your words right.

## Check spelling as you type

JeffPub puts a red wavy line under a word it does not know. Right-click the word to pick a suggestion, choose **Ignore All** (for this session), or choose **Add to Dictionary**.

To turn this off, click the arrow beside **Review > Proofing > Spelling** and click **Check Spelling as You Type**. The same choice is in **File > Options > Proofing**. It is one choice for all the JeffOffice apps and every window, and JeffPub remembers it for the next time you start.

## Your own words

Click **File > Options > Proofing > Custom Dictionary** to see the words you added, and to add, remove, find, import, or export them. The same dialog has a list of **Excluded Words**: words that are always marked as misspelled, even if a dictionary accepts them, and never offered as suggestions. An excluded word is that exact word, not its other forms, and adding a word to the dictionary takes it off the excluded list. Import and export use a plain text file with one word a line (UTF-8). Your lists are the same in every JeffOffice app and are never saved in a document.

## Check grammar as you type

JeffPub also looks for clear grammar and style mistakes in text, in text boxes, shapes, and tables. An issue gets a blue dotted line under it, and a misspelled word keeps its red wavy line. Right-click the issue to see what is wrong and to pick a suggestion, or choose **Ignore This Issue** or **Ignore All**. Text in a language that is not checked, and text marked "do not check", is skipped. To turn it off, click **File > Options > Proofing** and clear **Check grammar as you type**. It is one choice for all the JeffOffice apps.

**Which languages are checked.** Grammar is checked in English only, in every regional kind (American, British, Canadian, Australian, and the rest). Text in any other language is checked for spelling only, and gets no grammar marks. A paragraph is checked as the language it is marked as, and text with no language is checked as English, unless most of its words are not English words, as in a passage in another language that nobody marked. Extra spaces and spaces before marks are looked for only in sentences, not in headings, labels, lists of names, table cells that are not whole sentences, or citations. In a paragraph with more than one language, only the English is checked and the rest is skipped. Text that a file marks "do not check" is skipped too.

**Choose what it looks for.** Click **File > Options > Proofing > Grammar settings** to pick the kinds of issues: **Grammar** (verbs that do not agree, the wrong form of a verb, "a" and "an"), **Punctuation** (extra or missing spaces, commas, and hyphens), **Capitalization**, **Mixed-up words** (words that sound alike), **Repetition**, and **Style**. **Style** is off until you turn it on. It suggests, and it is not about mistakes: sentences of more than 40 words, the passive voice, three sentences in a row that begin with the same word, and wordy phrases ("in order to", "due to the fact that"). The choice is kept when you click **OK** in Options. It applies at once to the blue lines and to the Spelling pane (F7) in the open windows of this app, and to the other JeffOffice apps the next time they start.

**What it catches.** Slips that have one clear fix, each with the fix as a suggestion you can accept in one click. A word that needs an apostrophe ("dont", "isnt", "Im", "I cant"). Words that are mixed up ("it's" and "its" before or after a noun or a verb, "your" and "you're", "their" and "they're", "It is to hot" for "too hot", "apart of" for "a part of"). A verb that does not agree or is the wrong form ("He do not know", "There was two cars", "I seen it", "could of" and "couldn't of" for "could have", "suppose to"). A number before a singular noun ("two book"). A saying with a word wrong ("bare with me", "wreck havoc"). Words run together ("eventhough", "infront"). A sentence that asks a question but ends with a period ("What do you want."), a small letter after a question mark or an exclamation mark, and a word repeated across a line break. With **Style** turned on, it also suggests "anyway" for "anyways" and "regarding" for "in regards to". It flags only clear-cut cases, so it misses many mistakes, and it can be wrong: when a suggestion is not right for your sentence, choose Ignore This Issue. It does not check the harder cases, such as a verb far from its subject.

## Check the whole publication

1. Click **Review > Proofing > Spelling**, or press F7.
2. The **Check Spelling** dialog shows the first problem word under **Not in dictionary**, with **Suggestions** below it.
3. Pick a suggestion, or type your own in **Change to**.
4. Click **Change** for this word or **Change All** for every match. Click **Ignore** to skip it, **Ignore All** to skip it for this session, or **Add** to save it in your own word list.

JeffPub checks every text box, shape, and table, starting on the first page. When **Check grammar as you type** is on, the check goes on to the grammar issues after the spelling, and shows what is wrong in place of **Not in dictionary**. It says when it is done. It skips words in UPPERCASE and words with numbers. You can change that on the **Proofing** tab of **File > Options** (the **JeffPub Options** window).

## Set the language

Spelling and automatic hyphenation follow the language of the text. Text with no language set is checked as English (United States). JeffPub has dictionaries for English (United States, United Kingdom, Canada, and Australia), Spanish (21 regions, from Argentina to Venezuela, including Mexico and Spain), French, German, Italian, Dutch, and Portuguese (Brazil and Portugal).

1. Select the text.
2. Click **Review > Language > Set Proofing Language…**
3. Choose a language, then click **OK**. To find one, type part of its name in **Search by name**. Check **Do not check spelling** for text such as names or codes.

The list has every language, in the order of their names. Those with a dictionary say **checked for spelling**. Text in any other language is not checked, but it keeps its language when you save it as a JeffPub publication.

## Find a better word

- **Thesaurus:** click in a word and click **Review > Proofing > Thesaurus** (Shift+F7). Pick a synonym, which is a word with a similar meaning. Click **Insert** to replace your word. **Look Up** searches for the synonym you picked.
- **Research:** click **Review > Proofing > Research** (Alt+F7) to open the **Research** pane. Type a word in **Search for** and click **Look Up**.

Both use a thesaurus built into JeffPub, in English only. Nothing you type is sent online.

## Hyphenation

Hyphenation breaks long words with a hyphen at the end of a line, so lines look even. New text boxes hyphenate by default. To change that for new boxes, see **Automatically hyphenate in new text boxes** on the **Advanced** tab of **File > Options** (the **JeffPub Options** window).

To change one story, click in its text box and click **Review > Check > Hyphenation…** (Ctrl+Shift+H). You can also use **Text Box > Text > Hyphenation**. In the **Hyphenation** dialog:

- **Automatically hyphenate this story** turns it on or off.
- **Hyphenation zone** sets how much empty space a line may have at its end before JeffPub breaks a word instead.
- **Insert Optional Hyphen** adds a hyphen at the caret. It shows only if the word breaks there.
- **Add Optional Hyphens** adds one at every place a long word can break.

## Translate text

Select some text and click **Review > Language > Translate**. The Translate pane translates it on your computer and can replace the text or add the translation below it. See [Translate text](translate).

## Related

- [Find and replace text](find-replace)
- [The Review tab](tab-review)
- [Add and format text boxes](text-boxes)
