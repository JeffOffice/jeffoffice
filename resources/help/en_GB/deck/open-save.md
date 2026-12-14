# Open and save presentations
<!-- keywords: macros, macro-enabled, pptm, potm, ppsm, open, save, save as, otp, libreoffice, left out, close, new, recent files, pinned, file types, pptx, potx, ppsx, ppt, odp, template, show, rename, Ctrl+S, backup, file formats, old files, open document, kept, not shown, fonts, embed fonts, embedded fonts, missing font, save a copy, read-only, read only, open as copy, new window, backup copy, my templates, save as template, repair, open and repair, damaged -->

JeffDeck saves your work in .pptx files, and in .odp files, and opens several kinds of presentation files.

## Start a new presentation

Press Ctrl+N. A new window opens with a blank presentation. Or click **File > New** and then **Blank Presentation**. If the window you are in holds a new presentation that nobody has touched, the blank one takes its place. Otherwise, it opens in a window of its own.

## Save

Press Ctrl+S, or click **File > Save**. The first time, JeffDeck asks for a name and a place. After that, Save replaces the file with your latest work. A message at the bottom says "Saved" and the file's name.

A star (*) after the name in the title bar means you have changes you have not saved. Save often. If JeffDeck stops by surprise, see [Get back unsaved work](recover).

If a message says some objects "can't be saved in this kind of file yet", the file is saved, but JeffDeck had no way to write those objects. Keep the original file too. When you save an .odp file, the message lists what that kind of file can't hold. The section "Save as an .odp file" below tells what it can't hold.

## Save with a new name or kind

Click **File > Save As**, or press F12. Type a name, pick the kind, and click **Save**. The choices are:

- **Presentation (*.pptx)** is the normal choice.
- **Template (*.potx)** saves the slides as a pattern to start new presentations from.
- **Show (*.ppsx)** saves a presentation to be played.
- **Macro-Enabled Presentation (*.pptm)**, **Macro-Enabled Template (*.potm)**, and **Macro-Enabled Show (*.ppsm)** are the same three kinds for a presentation that holds **macros**. A macro is a small program that comes with a file. JeffDeck never runs macros, and it never reads or shows them. If you open one of these files and save it as the same kind, the macros are kept just as they were. If you save it as .pptx, .potx, or .ppsx, the macros are left out, and JeffDeck tells you so. A presentation that has no macros can be saved as these kinds too, but it has no macros to keep. If the macros in a file are too large to keep (more than 32 MB in one part, or 64 MB in all), JeffDeck leaves them out and tells you when you open it.
- **OpenDocument Presentation (*.odp)** saves the slides in the file kind that LibreOffice and other free programs use.
- **OpenDocument Presentation Template (*.otp)** is the template form of that kind.

If you leave off the ending, JeffDeck adds the one that goes with the kind. After a save, the title bar shows the new name, and you keep working in the new file.

A presentation you opened from a template is saved as a new presentation: **Save** asks for a name, so the template stays as it was. The same goes for one opened from an older .ppt, .pps, or .pot file. A presentation you opened from an .odp file is saved as an .odp file again, over the same file.

## Save a copy

Click **File > Save a Copy** and choose a name. JeffDeck writes the presentation to that file, and you keep working in the one you had. Its name and its unsaved changes stay as they were.

## Keep a backup copy

Click **File > Options**, and on the **General** tab turn on **Always create backup copy**. Each time you save, JeffDeck first copies the old file to one called "Backup of" plus its name, in the same folder. If the copy can't be made, the app asks whether to save without it. The answer is No unless you say Yes, and the file stays as it was.

## Save as a template

A template is a presentation you use as a starting point. Click **File > Save as Template** and type a name. The template (a **.potx** file) goes in **My Templates**, and your presentation is not changed. To start a new presentation from it, click **File > New**, and click the template under **My Templates**. The new presentation has no file of its own yet, so the template is not changed. To remove a template from the list, right-click it and choose **Remove from My Templates**.

## Open

Press Ctrl+O to pick a file at once. Or click **File > Open**, and then click **Browse**, or a name under **Pinned** or **Recent Presentations**.

The file opens in this window if it holds a new presentation that nobody has touched. Otherwise, it opens in a window of its own.

Right-click a name in the list to **Pin to list** (it stays at the top), **Unpin from list**, or **Remove from list**. A name in grey means JeffDeck can't find that file now.

## Other ways to open a file

On the **Open** page, click **More Ways to Open**. You can also right-click a name in the Recent list.

- **Open Read-Only** opens the presentation for reading only. You can look, move through the slides, and copy, but you can't change anything. The title bar says "Read-Only". If you press **Save**, JeffDeck asks for a new name, so the file you opened is not changed.
- **The bar at the top of a file open for reading only** says why, in one sentence, and what to do next. It starts with **Read-Only** and has a **Save a Copy** button. The sentence is one of these:
  - "You opened this file with Open Read-Only. To make changes, use Save a Copy."
  - "This file came from the internet or another computer. If you trust it, choose Enable Editing." The bar also has an **Enable Editing** button.
  - "The author marked this file as final. To make changes, go to File, Info, and choose Marked as Final."
  - "This file is set to always open read-only. To make changes, go to File, Info, and choose Always Opens Read-Only."
  - "This file can't be changed here. To make changes, use Save a Copy."
- **Open as Copy** opens the slides as a new presentation with no file of its own. **Save** asks where to put it.
- **Open in New Window** opens the file in a window of its own, even when the window you are in is empty.
- **Open and Repair** is for a .pptx or .ppt file that is damaged, for example one that was cut short when it was copied. JeffDeck recovers as much as it can: it reads every part that it can, keeps a part that stopped in the middle up to the place where it stopped, and leaves out a part it can't read. For an old .ppt file, it finds the slides by what is in them when the lists that say where they are kept are damaged or lost. Where the lists that say how the pieces of the file fit together are damaged, the program takes each piece to follow the one before it, and shows what it finds there. That part might belong to an older copy of the presentation or to another part of the file, so the message names the slide where it begins, and asks you to compare it with a backup if you have one. If the guess comes before the first slide, the message says the whole presentation was pieced together. If pictures could not be fully recovered, the message says so. If the list that gives the order of the slides is lost, the slides come in the order they were stored, which may not be the order they had. A file that has a password can't be repaired. The repaired slides open as a copy called "Repaired" plus the name, and a message tells you what was done. The damaged file is not changed.

## Files with a password

A **.pptx** or **.odp** file that asks for a password opens as usual: JeffDeck asks for the password, and you can try again if it is not right, or click **Cancel**. The file stays protected when you save it. To change or take off the password, use **File > Info > Encrypt with Password** (see The File screen). A copy saved as an .odp file keeps the password too.

## Fonts in the file

A font is the shape of the letters. Not every computer has every font. If a computer is missing a font your slides use, it draws the letters in another font. Then the slides can look different.

JeffDeck can put the fonts your slides use inside the file. Then the slides look the same on any computer. This is called embedding. JeffDeck does it each time you save. To turn it off, click **File > Options**, open the **Save** tab, and clear **Embed fonts in the file**.

- JeffDeck puts in only the fonts that come with it, such as Fraunces, Lato, and Open Sans. Other computers don't have those. It never puts in a font every computer has, such as Calibri or Arial. It leaves out a font whose licence says it can't be copied into a file.
- JeffDeck puts in each style the slides use: regular, bold, italic, and bold italic. If the slides use only the regular style, only that one goes in.
- JeffDeck puts in every letter of each font, not only the ones you used. So a person who opens the file can still change the words.
- The file gets bigger. Each style of a font adds about 40 to 700 KB (one KB is a thousand bytes). The file is squeezed when it is saved, so it grows by about half of that.

When you open a file that has fonts inside, JeffDeck uses them while the presentation is open. The slides look as they did where they were made. JeffDeck doesn't install the fonts on your computer, and it doesn't copy them anywhere. They belong to that presentation only: they don't show in your font lists, and no other presentation uses them. They go away when you close the presentation. If your computer already has a font, JeffDeck uses your own copy.

JeffDeck reads fonts from .pptx files made by other presentation programs, even when the program squeezed them. It reads fonts from .odp files too.

A file can carry a font that JeffDeck doesn't have. When you save, JeffDeck puts that font back in the file, as long as the slides still use it. It does this whether or not **Embed fonts in the file** is on. If a font in a file is damaged or can't be read, the message you see when you open the file says so.

## Kinds of files JeffDeck reads

- **.pptx, .potx, and .ppsx** are one format in three forms: a presentation, a template, and a show. JeffDeck reads and writes all three.
- **.ppt, .pps, and .pot** are the older kind. JeffDeck reads them but can't write them, so **Save** asks for a new name and saves a .pptx (a .ppsx for a .pps). It never writes over the original. An older file can hold animations, sounds, movies, charts, and other embedded objects that JeffDeck does not read yet. When you open one that has any, JeffDeck says which kinds it found, so you know what the slides will show without them.
- **.odp and .otp** are open document presentations and their templates. JeffDeck reads and writes both. An .odp opened here is saved as an .odp. An .otp is a template, so **Save** asks for a new name, and suggests an .odp.

If part of a file can't be read, JeffDeck opens the rest and lists what it left out. If the whole file can't be read, it says why.

## Save as an .odp file

An .odp file opens in LibreOffice Impress with your slides, masters, pictures, notes, and comments, and with the look that JeffDeck shows. It holds animations, slide transitions, custom shows, and the settings for the slide show too. The font of each word is saved by name, so a computer that doesn't have the font shows another one.

When you open an .odp file saved by JeffDeck, the comments with their replies, the animations that have a standard kind (entrance, exit, and emphasis effects, with their start, delay, length, amounts, and hiding after the effect), effects of your own that are not a standard kind (kept with their timing, so they play the same), the sounds that effects play, word-by-word and letter-by-letter builds of effects, motion paths (a path you drew is kept to four decimals of the slide, and a path that also turns or grows is kept too), effects that start when you click an object, effects on single paragraphs, the custom shows, and how the show plays come back as they were: a speaker, a window, or a kiosk, looping, animations and timings on or off, the first slide to show, and a custom show to play. A few things don't come back, and JeffDeck tells you which ones when you save: effects that change a colour, the pen and laser pointer colours, the narration and scroll bar choices, the last slide of a range, and the "done" mark on a comment. When you open a file from another program, JeffDeck keeps the animations it has a match for, and the message after opening counts those it left out.

An .odp file has no place for a few things. JeffDeck lists them after the save, in the message at the bottom of the window:

- **Charts, diagrams, and equations** are saved as pictures. You can see them, but you can't edit their numbers or parts in the .odp file.
- **Sections** are not saved.
- **Bevels and inner shadows** are left out, and so are glows and reflections on words. A shadow on words is kept. A reflection on a shape, a line with a gradient, a line of two or three strokes, and a shadow's size are kept in a way only JeffDeck reads. Another program shows the shape without the reflection, the line in its first colour, a single stroke, and the shadow at the object's size.
- **Animation effects** that change a colour are left out. The colour an object is dimmed to after its effect is left out too: the effect stays, and the object keeps its own colour. A click on a movie, to pause it or play it again, is kept. So are the sounds that effects play, and text that is animated by word or by letter.
- **A movie or sound that is linked** from another file, not kept in the presentation, keeps its address and its picture in the .odp file. LibreOffice plays it if it can find the file. Movies and sounds that are in the presentation are kept in the .odp file and play.

Keep your .pptx file too, if you need these things back.

## What is kept but not shown

Some parts of a file are things JeffDeck can't show or change yet. It keeps them with their slides and writes them back when you save, so they are not lost. They include animations, which play in the show, movies and sounds, which don't play yet, and a transition effect JeffDeck has no form for, which plays as a fade. Charts and diagrams show as they were saved. See [Welcome to JeffDeck](start).

## Related

- [Get back unsaved work](recover)
- [The File screen](file-screen)
- [Reuse slides from another presentation](reuse)
- [Print, PDF, and slide pictures](printing)
