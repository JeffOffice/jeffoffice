# JeffDeck

JeffDeck makes slide presentations and plays them full screen. JeffOffice is an
independent project, and JeffDeck aims to work with PowerPoint files and the
people who use them (compatibility and interoperability), and then to do more,
and do it better. It is the second JeffOffice app, built on JeffPub's shared
engine. This file holds its feature
list (moved here from the JeffOffice spec when building started, October 2026)
and how it is built.

**Ready to ship when** every file JeffDeck saves opens without a repair
message, and JeffDeck's slides match the reference pages about as closely as
JeffPub's pages match Publisher's. JeffDeck ships in JeffOffice 0.7.0 as a
preview: the first holds (all 64 reference presentations JeffDeck saved open
without a repair message), and the second is close but not yet measured on
the same yardstick as JeffPub's.

## Features

| Area | What it covers | Status |
| --- | --- | --- |
| Slides | Layouts, slide masters, themes and their variants, backgrounds, sections, the slide sorter, outline view, speaker notes, and notes and handout masters | Layouts, masters, notes, backgrounds, slide size, header and footer, sections (saved, and shown in the slides pane and Slide Sorter), Slide Sorter, Outline view: started. Themes: nine built-in ones (JeffOffice's own designs, each with four variants) in the Design tab's Themes gallery, applied to every slide or to the selected ones (a slide master of their own) or taken from another presentation file, with the Variants group and its Colors, Fonts, and Background Styles; saved as theme, slide master, and layout parts, and read back as they were |
| On a slide | Text, shapes, pictures, icons, Text Art, tables, charts, audio, and video. diagrams show as saved, and editing them follows; equations are typed and changed in the shared equation box | Text, shapes, tables: shown and saved; pictures: from a file or found online (Insert > Pictures > Online Pictures, from Openverse and Wikimedia Commons, with the title kept as alt text and the credit as a line under it), shown and saved; changes to a picture's colors (a brightness and contrast, gray, black and white from a threshold, a color made clear or changed to another, one color for all, a duotone, a turned hue, a tint: the children of the blip, picture fills and backgrounds too), kept as the file lists them, drawn as the presentation program draws them (a brightness and contrast as `a:lum` has them: the contrast times 1 / (1 - it), or 1 + it below 0, the distance from the middle, and the brightness moved by the mean of one and that, fitted to the reference pictures), made where the picture is drawn and saved as listed, in the order listed, the picture's bytes never touched (an .odp can say a picture's brightness, contrast, gray, and black and white, and no more: a picture with other changes, and a fill with any, is saved as the picture they make; the newer program's own corrections, `a14:imgProps`, are already in the picture's pixels and are not made again; not yet: the blip's alpha effects, blur, and fill overlay, which are neither drawn nor saved, and controls that change a picture's colors); icons (Insert > Icons, the 1,500 JeffPub has, put on the slide as SVG pictures an inch square): saved as the presentation program saves an SVG picture, a PNG in the blip and the SVG linked beside it; charts: drawn from their stored values and saved whole; diagrams: drawn from the drawing the file keeps of them (one picture on the slide: selected, moved, resized, copied, and deleted as a whole; printed as vectors) and saved whole with all their parts; equations: shown as the picture the file keeps beside them (in a text box with other words too) and saved whole; movies and sounds: put on a slide (Insert > Media), played in place while editing with a control bar, and in the slide show as the file says (in the click sequence, by themselves, or when clicked on; volume, looping, rewinding, full screen, hidden while stopped, trim, across slides), set on the Playback tab, and saved as the presentation program saves them; Text Art (Insert > Text Art, a gallery of the styles JeffPub has, its words changed in a box; old files' too): shown and saved, its shadow too; effects on words (a run's effect list: outer and inner shadows, a glow, a reflection, as a file says them or as the Shadow button gives them) drawn under the letters as the presentation program draws them (a shadow's blur is a Gaussian a third as wide as its radius, its distance and blur shrink with text the program shrank to fit, the same on screen, in the show, and in a PDF, where a blurred effect is a 300 dpi picture), read from the run and from the list styles, masters, and layouts it inherits from, and saved as the file had them (the Shadow button's, as the program writes it); a shape's shadow on a slide is blurred the same way; not drawn: soft edges on words, bevels, and 3-D turns |
| Editing | Find and Replace across the slides and their notes, and the right-click menu | Home > Editing has Find (Ctrl+F), Replace (Ctrl+H), and Select (Select All, Select Objects). Find and Replace is a pane on the right: it searches the text of every slide in order from the current one (titles, text boxes, shapes, table cells, Text Art words, and, unless turned off, speaker notes), with Match case and whole words only, shows each match on its slide, and replaces one match or all of them (Replace All is one undo step and says how many). The search itself is JeffPub's, moved to `libs/page/app/findreplace`. A right click on a slide (or Shift+F10 or the Menu key, at the selection) opens a menu built from the ribbon's own actions: spelling suggestions, clipboard, font, paragraph, bullets, numbering, link, and thesaurus for text being typed in; clipboard, delete, edit text, group, order, alignment, link, and comment for an object; paste, layout, reset, background, grid and guides, and the ruler for the slide. Not yet: Replace Fonts, the Selection Pane, paste choices, save as picture, size and position, alt text |
| Motion | Slide transitions, including Morph, and animations (entrance, emphasis, exit, motion paths) with the animation pane and timings | Ten transitions with a Transitions tab, read from and saved to the file (an effect JeffDeck has no form for plays as a fade and is saved as it was); Morph, as the file stores it (`p159:morph`, with a fade for older readers), pairs the objects of two slides (a name that starts with `!!`, the same name, the same text, the same picture, the same kind of shape; the nearest first) and moves each pair from one slide's place, size, turn, fill, and line to the other's, fades what has no pair, and moves the words or the characters two texts share (Effect Options: Objects, Words, Characters; a morph takes 2 seconds); a text over 16,000 characters, a turned or flipped box, and a slide of more than 1,000 objects play as Objects or a fade; objects inside a group, and tables, move whole and dissolve rather than change shape; JeffDeck has no place to name an object, so a `!!` name only comes from a file; animations play in the show click by click (appear, fade, wipe, split, moves, turns, sizes, pulses, motion paths, builds by paragraph; other effects play as a fade) and are edited on an Animations tab and in an Animation Pane: 8 entrance, 8 exit, and 4 emphasis effects, and 64 motion paths in 6 groups, each with its directions, amounts, start (on click, with, or after the one before), delay, duration, smooth start and end, repeats, rewind, hiding after the effect, and a build by paragraph; Preview plays them; saved as the presentation program writes them, so it lists each by its own name; an effect JeffDeck has no kind for is kept as it was and listed as Custom (it can be moved, removed, and started another way); not yet: triggers (an effect that waits for a click on a shape), sounds, dimming after an effect, effects that change a color |
| Slide Show | Full screen, Presenter View on a second screen (notes, next slide, timer), pen and highlighter, rehearsed timings, custom shows, and looping for kiosks | Full screen, Presenter View, rehearsal (Alt+F5); pen, highlighter, laser pointer, and eraser, in the show and in Presenter View (kept ink becomes one freeform line for each stroke); Set Up Slide Show (by a speaker, in a window, or at a kiosk; loop; without animation; all slides, a range, or a custom show; by hand or by timings; pen and laser colors); custom shows; Rehearse Timings; Use Timings. The settings are saved in ppt/presProps.xml (p:showPr, with the laser color in its extension) and the custom shows in ppt/presentation.xml (p:custShowLst), and read back; a right click in the show opens its menu |
| Working together | Comments on slides, and reusing slides from another presentation | Comments: read, shown, edited, and saved (the presentation program shows them with their replies); Reuse Slides, keeping the source's design or taking this one's |
| Output | Printed slides, notes pages, and handouts, with print preview; PDF and pictures. Video export follows the first release | Print with preview, PDF (slides, notes pages, handouts, outline), slide pictures |
| Updates and privacy | Checks for a newer version when it starts; usage statistics and crash reports only for people who chose to share, as JeffPub does | Checks at start (File > Options turns it off, for every JeffOffice app); on Windows the update installs the whole suite (JeffOffice-Setup.exe), elsewhere it opens the release page; one app offers a version once a day, the other waits for tomorrow. Statistics and crash reports go out only when the choice (one for the suite, asked once by whichever app starts first, or by setup) is yes; a ping and a report say they are JeffDeck's; commands are counted by id and files by kind (file.open.pptx, file.save.potx, ...), never by name. The collector keeps each app's figures apart |
| Files | .pptx, .potx, .ppsx, .odp, and .otp; opens .ppt | Reads .pptx, .potx, .ppsx, .ppt, .odp, and .otp; saves .pptx, .potx, .ppsx, .odp, and .otp (an old .ppt, .pps, or .pot is saved under a new name, never written over). An .odp is written as ODF 1.3 the way LibreOffice Impress writes its own: a master page for each slide master and each layout that has graphics or a background of its own, every slide with its objects, text (every property explicit, a list style for each run of bullets or numbers), pictures, movies and sounds (kept in the file, with the calls that play them), tables, notes, comments, transitions, animations (the effects JeffDeck plays, as the other suite writes them), text the presentation program shrank to fit (at the size it was shrunk to), footers, custom shows, and the show settings; charts, diagrams, and equations go as the pictures JeffDeck shows, and what has no form there (sections, reflections, bevels, and effects of color) is left out and listed in the message after the save. The reader reads back all of it, including effects of a kind with no standard form, the sounds that effects play (kept in the file), and text built by word or by letter. All 64 reference presentations JeffDeck saved as .pptx open without a repair message (its 10 designs and 54 real ones, old .ppt files among them), and LibreOffice opens all 64 saved as .odp, every slide there Fonts: a saved .pptx embeds the bundled fonts its text uses (the styles it uses, all characters, as an uncompressed Embedded OpenType part; Options > Save > Embed fonts in the file, on by default; never a font everyone has or one whose license says no), and a file's own embedded fonts (in a .pptx, squeezed with MicroType Express as the presentation program writes them, or plain; in an .odp, as files) are used while it is open (under private names, so they belong to that presentation alone and never replace a font of the same name for the program or another presentation), held to limits, and written back while the text uses them. Not yet: the fonts in an old .ppt |

## How it is built

```
apps/deck            JeffDeck: the window, slides, notes, the slide show,
                     the .pptx reader and writer
libs/page            pages of placed objects: the document, its drawing,
                     the editor, the canvas (shared with JeffPub)
libs/shell           the window parts every app shares
libs/office          Office Open XML: packages, themes, DrawingML
libs/text            the text engine
libs/draw            shapes, fills, outlines, placed objects
libs/base            colors, fonts, files, PDF
```

- **The model.** A presentation is a shared `Document`: each slide is a
  `Page`, each slide layout a `MasterPage` whose `baseId` is its slide
  master, and the masters say which they are in their `props` ("kind":
  "master" or "layout", a layout's "type" as presentation files name it).
  Placeholders are text boxes whose `role` is `ph:<type>` or
  `ph:<type>:<index>`; a layout's and a master's are prompts that new slides
  copy and that never show on the slides themselves. A slide's speaker notes
  are a story (`notesStoryId`); hidden slides, transitions, and what the
  reader keeps for writing back are in the page's `props`; the theme is the
  document's `appData`. See `apps/deck/core/deck.h`.
- **Themes** (`apps/deck/core/themes.cpp`, `themeapply.cpp`). A theme is a
  slide master, its layouts, and a theme part. The nine built-in ones are
  made from the standard master and layouts by giving each its own text
  places, fonts, colors, and shapes drawn on the master (a theme's presentation
  is what the galleries draw and what applying takes). Colors are plain
  colors on the objects, as files hold them (saving finds the theme's colors
  in them again), so a change of colors swaps each color of the old scheme for
  the new scheme's; text and shapes on a dark background use the four dark
  and light colors, so they trade places when a background turns light or dark.
  Applying a theme copies its master and layouts in (`Copier`), moves each
  slide to the layout of its kind with `applyLayout`, and sets text that
  followed the old layout in the new layout's look.
- **Layout lists.** A new slide's placeholder takes its layout's first
  paragraph (list, indent, spacing, text size) for what is typed in it, and
  Increase and Decrease List Level take the layout's paragraph of the new
  level (`changeListLevel`). The saved file leaves an empty paragraph's bullet
  to the layout, as the presentation program does, and says each level's
  bullet in the slide master's body style; a file leaves an empty paragraph
  out of its list, so a window gives an opened presentation's empty
  placeholders their lists (`inheritLayoutLists`).
- **Undo** is the shared editor's: every change is one step that restores the
  whole document.
- **Files.** `.pptx` is ECMA-376 PresentationML: `libs/office` reads the
  package, the theme, and the DrawingML shapes and text that slides share
  with documents and spreadsheets; `apps/deck/io` reads the presentation's
  own structure (masters, layouts, slides, notes) on top.
- **Nothing in a file is lost.** What JeffDeck can't show yet (animations) is kept with the slide to be written back. A chart, a
  diagram, or an equation is a picture on the slide, with what it is
  made of in the page's `props` ("charts", each with a "kind"); saving writes
  the real thing again. A duplicated slide keeps them; a copy of the picture
  pasted on a slide is only a picture.
- **An old .ppt is read as the program draws it.** A pattern fill is the
  bitmap's white in the fill color and its black in the back color; the
  drawing group's default property tables are not read (the program draws a
  shape from its own properties and its master's); a gradient that names no
  shade type is curved (gamma and sigma) when opaque and straight when a color
  is clear in part; text in a symbol font (Symbol, Wingdings) is the Unicode
  character that looks like it (`symbolTextToUnicode`).
- **Text is set as on a slide.** A presentation's `Document::slideText`
  switches the shared text engine to the presentation program's rules: a
  single line is 1.2 times the text size whatever the font, a wider line's
  extra space is above it, the paragraph at the top of a box takes no space
  before it, an empty paragraph shows no bullet, text doesn't wrap around
  objects, and what doesn't fit runs out of its box instead of hiding.
  A frame whose file says it doesn't wrap its text (`wrap="none"` in a
  .pptx, `fo:wrap-option="no-wrap"` in an .odp, wrapText 2 in an old .ppt;
  `TextItem::noWrap` and `ShapeItem::noWrap`) sets each paragraph on one line,
  against the frame as its alignment says, and writes that back.
  A line that isn't single sits its baseline 3/4 of the way down it when
  it is taller than a single one, and a font's descent above its bottom
  (but no higher than 3/4 down) when shorter, for all slide text; space
  given as a share of the line (`spcPct`) follows the size the text is
  drawn at, a share kept beside the points it came to until the margin is
  set to something else. Text the presentation program shrank to fit
  (`a:normAutofit`) is drawn as the reference pages show it:
  sizes are whole points (28 points at 85 percent are 24), a line is 1.2
  times that size less `lnSpcReduction` points of percent, and the
  indents, tab stops, letter spacing, exact line spacing, and space in
  points stay as written (the rules are on `LayoutEnv::slideLines`).
  Publications keep JeffPub's rules.
- **Tests.** `tests/deck` (program `jdtests`) and `tests/office`
  (`officetests`), run on every push on Windows, macOS, and Linux.

## Reference files

The reference is a set of pages and slide pictures of 54 real presentations
(1,028 slides) and of 10 built-in designs (one slide per layout, 144 slides).
They stay on the build machine, never in this repository.
