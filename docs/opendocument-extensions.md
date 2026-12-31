# What JeffOffice adds to OpenDocument files

The standard has no place for some things the programs keep. Each is written in a form other programs skip, and read back by ours. The `loext` attributes are the ones other office suites write on the same elements (namespace `urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0`); the `jo` names are ours (namespace `urn:jeffoffice:odf-extension`), declared where they are used.

## Comment conversations (replies and resolved comments)

The standard's comment is one note with an author, a date, and words, and it has no reply and no resolved state. The shared code is `libs/office/office/odfthread.h`.

### In an `.odt` file

Each comment is its own `office:annotation` in the text, as it always was, and a conversation adds two attributes to it:

- `loext:parent-name` holds the `office:name` of the comment this one replies to.
- `loext:resolved="true"` marks a resolved comment.

A comment that is replied to has an `office:name`. A parent name that matches no comment, the comment's own name, a name over 256 characters, or a loop of replies is ignored, and that comment becomes a top comment. A file with no replies and nothing resolved is written with neither attribute.

### In an `.ods` file

Other spreadsheet programs read one annotation to a cell, so a conversation is still **one** annotation on its cell, holding the words of every comment (each as "Author: words", a blank line between comments), with the box, the size, the place, and the shown state a note has. Two things are added for the programs that know them:

- `loext:resolved="true"` on the annotation when the whole conversation is resolved (its first comment is).
- After the words, one `jo:thread` element (marked `office:process-content="false"`, so a program that does not know it shows none of its words a second time) with a `jo:comment` for each comment, in order. A `jo:comment` has `jo:id`, and, when they apply, `jo:parent` (the `jo:id` of the comment replied to), `jo:author`, `jo:date`, and `jo:resolved="true"`; its content is the comment's words.

JeffCrunch restores the conversation only while the annotation's visible words are still exactly the words made from the `jo:comment` elements. If another program changed them, the visible words win: the extension is dropped and the cell has a plain note. JeffCrunch also reads the form other suites write for a conversation, several annotations in one cell naming each other with `loext:parent-name`. At most 500 comments are read for a cell, and 400,000 for a workbook; what is past a limit is read as the words of a plain note.

The person ids and the mentions an `.xlsx` conversation has are not kept in an `.ods` file, and the save says so.
