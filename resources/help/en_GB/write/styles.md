# Use styles
<!-- keywords: list style, save a list style, multilevel list style, list styles, manage styles, locked style, lock a style, limit formatting, restrict formatting, export styles, template file, dotx, hide a style, recommended styles, styles, style, styles pane, heading, normal, create style, new style, modify style, change style, based on, next style, update automatically, gallery, character style, paragraph style, ctrl+alt+shift+s -->

A **style** is a saved set of looks: a font, a size, spacing, and more. When you give a style to a paragraph, the paragraph takes all of its looks at once. When you change the style, every paragraph that has it changes too. That is why styles keep long documents tidy.

JeffWrite has two kinds:

- A **paragraph style** sets the look of whole paragraphs. **Heading 1** and **Normal** are paragraph styles.
- A **character style** sets the look of the words you select. **Strong** is a character style.

## Give a style to your text

1. Click in a paragraph, or select the words you want to change.
2. Click a style in the **Styles** gallery on the **Home** tab. Or press **Ctrl+Shift+N** for Normal, or **Ctrl+Alt+1**, **Ctrl+Alt+2**, or **Ctrl+Alt+3** for Heading 1, 2, or 3.

A paragraph style goes to every paragraph you touch. A character style goes to the words you selected.

## Open the Styles pane

Click the small arrow at the corner of the **Styles** group, or press **Ctrl+Alt+Shift+S**. The **Styles** pane opens on the right. It lists the styles of your document, each in its own look.

- The style at your cursor is in bold, with an arrow before its name.
- Click a style to give it to your selection.
- Use the list under the styles to choose which ones to show:
  - **In Use** shows only the styles your text uses.
  - **All Styles** shows every style, including ones your document does not have yet. A style is added to the document the first time you use it.
  - **Recommended** shows the styles that are meant to be seen. A style that is hidden until it is used appears here once you use it.
- Click **Manage…** under the list to choose, for each style, whether it is **Recommended** (shown in the gallery), whether it is **Hidden** (left out of every list), and its **Order in the lists**. A lower number comes first. Click **OK**, and all the changes happen in one step, so one **Undo** takes them back.
- In **Manage…**, click **Delete** to remove a style you made. Paragraphs that had it go back to Normal, and the styles that were based on it are based on what it was based on. Styles that come with JeffWrite can't be deleted. Deleting is one step, so **Undo** brings the style back.
- In **Manage…**, click **Import from file…** to copy styles from another document. Pick the file, check the styles you want, and click **OK**. A style that needs another style brings it along. Styles you already have are left alone unless you check **Replace styles that have the same name**. Importing is one step to undo.
- In **Manage…**, click **Export to file…** to save some of your styles in a template file (a **.dotx** file). Check the styles you want, click **OK**, and pick where to save it. Another document can take them from that file with **Import from file…**. A style that needs another style brings it along.
- Check **Locked** for a style to lock it. Then check **Limit formatting to the styles that are not locked** to turn the limit on. While the limit is on, nobody can format text by hand, such as with **Bold** or **Centre**, and nobody can use a locked style. They can still use every other style. The status bar says so when a command is turned down. Uncheck the box to turn the limit off. If the document is protected with a password, stop that protection first, in **Review > Restrict Editing**. The limit and the locks are saved in the file.
- Under the list, the **Sort** box puts the styles in order. **Alphabetical** goes by name. **As Recommended** puts the most useful styles first. **By Type** lists paragraph styles, then linked styles, then character styles. **Based On** groups each style with the style it is built on.

## Make a style from your text

1. Format a paragraph the way you want it. For example, make it bold, centre it, and set the size.
2. Click **New Style** at the bottom of the pane, or click **Create a Style** on the **Home** tab.
3. Type a **Name**. A name can have up to 255 letters, and it cannot be the name of another style.
4. Check the other choices, and click **OK**.

The **Style type** can be **Paragraph**, **Character**, or **Linked**. A linked style is a paragraph style with a character style of the same look beside it (named like the paragraph style, with "Char" added), so the look can be given to a whole paragraph or only to some words. When you change the paragraph style later, its character style takes the new look too.

A **Table** style looks after the lines, the header row, and the banded rows of a table, and a **List** style looks after the numbers or bullets of a list. For these two, type the **Name** and click **OK**, and the box for that kind opens with the name already in it. A list made this way is always saved as a list style. A table style or list style is not kept when you save the document as an .odt file (table styles) or an .rtf file (both); Check Compatibility (File > Info) tells you.

**Available in** chooses **Only in this document** or **New documents based on this template**. With the second choice the style is also saved in the template that new documents start from.

The new style is saved with your document, and your paragraph takes it. One **Undo** (Ctrl+Z) takes the style back.

## Change a style

1. Click in a paragraph that has the style. Or click the style in the pane.
2. Click **Modify** at the bottom of the pane, or click **Modify Style** on the **Home** tab.
3. Change what you want, and click **OK**.

The dialog has these choices:

- **Name** is the name of the style. A style that comes with JeffWrite keeps its name.
- **Based on** is the style this one starts from. The new style looks like that style, except for what you change. If you change the base style later, this style follows.
- **Style for the following paragraph** is the style the next paragraph gets when you press **Enter** at the end of this one. A heading is usually followed by Normal.
- **Font**, **size**, **Bold**, **Italic**, **Underline**, and **colour** set how the words look.
- **Alignment**, **indentation**, **spacing**, and **line spacing** set how paragraphs look.
- **Add to the style gallery** puts the style in the gallery on the **Home** tab.
- **Update automatically** makes the style follow your formatting. When you change a paragraph that has this style, the style changes to match, and so do all the other paragraphs that have it.

When you change a style, the paragraphs that have it change. If you gave a paragraph a look of its own, such as one red word, it keeps that look.

If you click **OK** without changing anything, the document is not changed.

## See where the look of your text comes from

Click **Style Inspector** at the bottom of the Styles pane. The pane follows your cursor, in the text, a header, a footer, or a note, and shows three things:

- The **Paragraph style** of the paragraph. If the paragraph is in a table, the table's style is named under it. Under the name, "Plus" lists what the paragraph says by itself on top of its style, such as its alignment, indents, spacing, lines, tab stops, borders, shading, page break before, outline level, numbering or bullets, and text direction. **Clear Paragraph Formatting** takes those off, so the paragraph looks as its style says. What a table's style gives its paragraphs is not listed, because it is not the paragraph's own.
- The **Character style** of the text, if it has one. **Clear Character Style** takes it off.
- The **Text formatting** the letters have by themselves, such as a font, a size, bold, a colour, hidden text, or a border. **Clear Character Formatting** takes it off, so the letters look as their styles say. The language of the text and its character style stay.

Select text first to clear only that text. With no text selected, the pane describes the letter before the cursor, and **Clear Character Style** and **Clear Character Formatting** act on the whole stretch of letters around the cursor that look the same as that letter. If you select several paragraphs or letters that differ, the pane says "Several styles in the selection" or "Several looks in the selection", lists what the selection has, and the buttons act on all of it.

Each button is one step, so **Undo** (Ctrl+Z) brings the look back, and the cursor stays where it was. Changing a style never makes its paragraphs say the look themselves, so a paragraph that follows its style shows nothing under "Plus". Shift+F1 still opens Reveal Formatting, which shows the look itself.

## Update a style to match your text

Format a paragraph the way you want. Then click **Update Style to Match Selection** on the **Home** tab. The style of that paragraph takes on the changes you made, and every paragraph with that style follows.

## Save a list as a list style

A **list style** is a numbered or bulleted list with a name. It keeps all nine levels: the number or bullet of each level, its text, where it starts, and where the text sits.

1. Click **Multilevel List** on the **Home** tab, and then **Define New Multilevel List…**.
2. Set up the levels the way you want.
3. Tick **Save as a list style** and type a name. If the name is empty or already used, the box says so and stays open.
4. Click **OK**. The selected paragraphs take the list style.

The list style now shows in two places: under **List Styles** in the **Multilevel List** gallery (the first 100), and in the **Styles** pane (all of them). Select paragraphs and click its name to give them the list style.

- **Change it.** Click **Multilevel List**, **Modify List Style**, and the name, or choose the list style in the **Styles** pane and click **Modify…**. Every paragraph that has the list style changes with it, in the text and in headers, footers, and notes. In the text it is one step, so one **Undo** takes it back.
- **Delete it.** Click **Multilevel List**, **Delete List Style**, and the name. The paragraphs keep their numbers and bullets exactly as they look. They just no longer follow a style.
- **Save it in a file.** A list style is kept in a `.docx` file as a numbering style, and in an `.odt` file as a list style. It comes back as a list style when you open the file again. A file can have up to 1,000 list styles, and the rest are used as plain lists.

A level can still be linked to a paragraph style, as in any multilevel list. The paragraph style is then numbered by the list style, and **Modify List Style** shows the link so you can change it.

If the box has no list to give the style to (the selected text is locked, for example), no list style is saved, and a message says so.

## Change how the numbers or bullets look

You can give the numbers or bullets of a list their own font, size, colour, bold, italic, or underline, without changing the words beside them.

1. Click a number or bullet in the list. Or put the caret in an item and press **Alt+Shift+N** (**Select Numbers**, also in the right-click menu under **Bullets and Numbering**). The numbers of that level of the list show as selected, and a message in the status bar says so.
2. Choose what you want: a font or size on the **Home** tab, **Bold**, **Italic**, **Underline**, a colour, or the **Font** box (**Ctrl+D**), which then shows the numbers' own font.
3. Press **Escape**, click in the text, or move the caret to go back to the words.

The change is for every number or bullet of that level in that list, and each choice is one step, so one **Undo** takes it back. Any other command, and typing, **Delete**, **Paste**, and **Cut**, first let the numbers go and then work on the words as usual. This works the same for a list in the text, in a table cell, in a header or footer you are editing, in a footnote or endnote you are editing, and in a text box you are typing in. The look is kept in `.docx`, `.odt`, and `.rtf` files. In an `.rtf` file, the font, size, bold, italic, underline, and colour of the numbers come back when you open the file again.

## Related

- [Change how text looks](font)
- [Copy a look with Copy Formatting](format-painter)
- [Use JeffWrite with the keyboard](keyboard)
