# JeffOffice

> **JeffOffice is an independent project. It is not affiliated with, endorsed by, sponsored by, or supported by Microsoft Corporation.** See [Legal notices](#legal-notices).

JeffOffice is a free, open-source office suite for **Windows, macOS, and Linux**. It has four apps today:

- **JeffPub**, for desktop publishing: flyers, newsletters, brochures, business cards, certificates, and other print pieces. It opens and saves Microsoft Publisher files.
- **JeffDeck**, for presentations: it makes slides, plays slide shows, and opens PowerPoint files (`.pptx` and the older `.ppt`) and OpenDocument presentations (`.odp`), and saves `.pptx` and `.odp`.
- **JeffWrite** (a beta), for documents: it opens `.docx`, the older `.doc`, `.rtf`, and `.odt` files and saves `.docx` and `.odt`, with tables (and editing them), headers and footers, footnotes and endnotes, fields and cross-references, tracked changes and comments, pictures (insert, size, move, and wrap them) and text boxes, page setup, a ruler, styles (a Styles pane, and making and changing styles), Copy Formatting, Go To, drag-and-drop of text, spelling, printing, and PDF export.
- **JeffCrunch** (a beta), for spreadsheets: it opens workbooks (`.xlsx` and `.xlsm`, the older `.xls`, OpenDocument `.ods`, and text files of values such as `.csv`), including ones protected with a password, and saves `.xlsx` (and `.xls` and `.ods` copies), with formulas (you can click cells while you type one), formatting, sorting and filtering, pivot tables, charts, and printing.

More apps are on the way: JeffMail for email and calendars, and JeffBase for databases. Each will come in an update once it's ready.

JeffOffice is an independent project. Its goals are compatibility and interoperability, so that it works with Office files and the people who use them, and then to do more, and to do it better.

> **Status:** beta (0.27). JeffPub's and JeffDeck's features are in place and are being polished; JeffWrite and JeffCrunch are betas, with the main features working and more still being built (see [JeffWrite](#jeffwrite) and [JeffCrunch](#jeffcrunch)). Downloads are on the [Releases page](https://github.com/JeffOffice/jeffoffice/releases):
>
> - **Windows:** `JeffOffice-Setup.exe` installs JeffPub and JeffDeck (you can leave JeffDeck out), and JeffWrite and JeffCrunch if you tick them. No administrator rights are needed. The last page of the installer says where to find the apps: in the Start menu.
> - **Mac:** `JeffOffice-<version>.dmg` holds all four apps. It isn't signed yet, so macOS asks before opening each one the first time.
> - **Linux:** `jeffoffice_<version>_amd64.deb` installs all four apps on Debian, Ubuntu, and their relatives (`sudo apt install ./jeffoffice_<version>_amd64.deb`; it replaces an earlier `jeffpub` package). Installing the `.deb` also adds our apt repository, so later versions come with your system updates ([steps, minimum versions, the signing key's fingerprint, and how to leave the repository out](docs/linux-install.md); Ubuntu 22.04+ or Debian 12+). For most other distributions there's an AppImage of each app (`JeffPub-<version>-x86_64.AppImage`, `JeffDeck-<version>-x86_64.AppImage`, `JeffWrite-<version>-x86_64.AppImage`, and `JeffCrunch-<version>-x86_64.AppImage`): make the file executable and run it.

**What you need:** a 64-bit computer whose processor has SSE4.2, which every PC processor made since about 2010 does (every Mac that can run macOS 12 does too), and one of these systems: Windows 10 or 11, macOS 12 or newer, or 64-bit Linux with glibc 2.35 or newer (Ubuntu 22.04 or Debian 12 or newer). Windows 10 and 11 and macOS 12 only run on such processors. On Linux with an older one, JeffOffice shows a message saying so and does not start.

## JeffPub

### Why JeffPub exists

Microsoft is retiring Publisher. Microsoft 365 subscribers lost access to Publisher on October 1, 2026, and support for the last standalone version ends on October 13, 2026 ([Microsoft's announcement](https://support.microsoft.com/en-us/publisher/microsoft-publisher-will-no-longer-be-supported-after-october-2026)). Microsoft suggests converting existing publications to PDF or Word before then.

JeffPub was started in response. It gives the people, small businesses, schools, and publishers who built years of work in Publisher a free, open-source program that keeps opening, editing, and printing those `.pub` files, on Windows, macOS, and Linux, without a subscription and without depending on any one company's product plans.

### What it does

- **Page layout.** Free-form frames on a page: text boxes, pictures, shapes, tables, and Text Art headings. You can move, resize, rotate, group, align, and layer them, and they snap to margins and guides.
- **Linked text boxes.** A long story flows from one text box to the next, across columns and pages, the way newsletters need.
- **Master pages** for headers, footers, and page numbers that repeat on every page.
- **Color and font schemes.** Change one scheme and the whole publication recolors or changes fonts.
- **Templates and building blocks**, including flyers, newsletters, brochures, cards, calendars, and certificates.
- **Mail merge** from a CSV list.
- **Design Checker**, which finds text that doesn't fit its box, objects that run off the page, and low-resolution pictures.
- **Print and export** to PDF and PNG.
- Rulers, guides, a pages pane, zoom, and a two-page spread view.
- **Microsoft Publisher files.** Opens `.pub` files from every version of Publisher since Publisher 98, and saves publications back to `.pub` so they can be shared with Publisher users. JeffPub also has its own open format, `.jpub`.

Every feature and where it stands is listed in [the feature lists](docs/features/README.md): one per app, starting with [JeffPub's](docs/features/jeffpub.md).

## JeffDeck

JeffDeck makes presentations and plays them as slide shows.

### What it does

- **Slides** with layouts and slide masters, themes and their color variants (nine built in, or the theme of another presentation), backgrounds, slide size, headers and footers, sections, and speaker notes. Work in Normal view, the Outline, or the Slide Sorter, reuse slides from another presentation, and make slides from a text or Markdown outline.
- **On a slide:** text, shapes, pictures (from your computer or the open Online Pictures libraries), icons, tables, Text Art, charts (put in from a gallery of kinds, or drawn from the numbers a file saved with them), connectors that stay attached to the shapes they join, equations typed and changed in an equation box, and diagrams (shown as the presentation program drew them, and saved back whole).
- **Animations** made and changed on the Animations tab and in the Animation Pane: entrance, emphasis, and exit effects and motion paths, with their directions, timing, and order, saved so the presentation program lists each by name.
- **Slide shows** full screen or with Presenter View on a second screen (your notes, the next slide, and a timer), with transitions between slides (Morph among them) and animations that play click by click. Draw on slides with a pen or highlighter, point with a laser pointer, make custom shows, run a show at a kiosk that loops by itself, and rehearse to record how long each slide stays up.
- **Movies and sounds** put on a slide (Insert > Media) play in place while you edit, with a control bar, and in the slide show as the file says: at a click, by themselves, or when clicked on, with their volume, trim, looping, and full screen. The Playback tab sets them.
- **Comments** on slides, with replies, which other presentation programs show too, and **Compare**, which brings in another version of the presentation so you can accept or reject each change.
- **Print and export** slides, notes pages, handouts, and the outline, to paper or PDF, and slides as pictures. **Pack and Go** copies a presentation with its movies, sounds, and fonts to a folder or a `.zip` for another computer.
- **Presentation files.** Opens `.pptx`, `.potx`, `.ppsx`, and the older `.ppt` files from Microsoft PowerPoint, and OpenDocument presentations (`.odp`, `.otp`); saves `.pptx`, `.potx`, `.ppsx`, `.odp`, and `.otp`. A saved `.pptx` carries the fonts JeffOffice brings that others may not have, so it looks the same on their computers.

### Not yet in JeffDeck

Slides drawn a little differently from the presentation program's in places (most often text it shrank to fit its box, a picture's brightness and contrast, and some text shadows); editing diagrams and some parts of a chart (they're shown and kept); and animation triggers, sounds, and color effects (kept as the file has them). Help covers what JeffDeck does today, and [docs/jeffdeck.md](docs/jeffdeck.md) lists each feature and where it stands.

## JeffWrite

JeffWrite writes and edits documents. It's a **beta**: about 3 of 4 pages lay out within a small difference of the original program on documents it was never tuned on, and some features are still being built.

### What it does

- **Pages as they print**, in a continuous view with zoom, laid out as the document's own settings say: page size and margins, sections, columns, facing pages, page borders, and line numbers.
- **Editing** with undo: typing, the clipboard, character and paragraph formatting (the Font dialog among it), bulleted and numbered lists, styles, tables, fields, tracked changes and comments, Compare (two versions shown as tracked changes), page and section breaks, and page setup.
- **What a document holds:** tables, headers and footers with page numbers and other fields, footnotes and endnotes, pictures and text boxes that the text wraps around, frames, form fields and content controls, and equations (typed and changed in an equation box, and shown on the page as a line of text).
- **Find and Replace**, and **spelling** as you type, with suggestions and the Spelling pane (F7).
- **Print and export** to paper or PDF, with copies, page ranges, and a preview. **Pack and Go** puts a document with its fonts and pictures in one package for another computer.
- **Document files.** Opens `.docx`, `.docm`, `.dotx`, and `.dotm`, the older `.doc` and `.dot`, `.rtf`, and `.odt` (also `.fodt` and `.ott`); saves `.docx`, `.dotx`, and `.odt`. A `.doc`, `.rtf`, or `.fodt` file is saved as a new `.docx` or `.odt` file. What JeffWrite doesn't show or edit yet is kept and saved back as the file had it.

### Not yet in the beta

Pages drawn a little differently from the word processor's in places (most often where a line or a page breaks); editing the pictures, shapes, and tables inside headers, footers, and notes; equations laid out as they are printed (they're shown as a line and kept); saving `.rtf` files; a Draft view; and the vertical ruler. Help covers what JeffWrite does today, and [docs/jeffwrite.md](docs/jeffwrite.md) says where it stands.

## JeffCrunch

JeffCrunch makes and edits spreadsheets. It's a **beta**: it opens most workbooks the way they were laid out and works their formulas out, and some features are still being built.

### What it does

- **Sheets as they were saved**: column widths and row heights, fonts, colors, borders, merged cells, frozen panes, number formats that turn a stored number into a date, a percent, or a price, and conditional formats (color scales, data bars, and icons).
- **Editing** with undo: typing numbers, text, and formulas, formatting cells and cell styles, cut, copy, and paste, filling cells, inserting and deleting rows, columns, and sheets, sizing, and finding and replacing.
- **Formulas** worked out as you type, with more than 200 functions, names, and the other sheets of the workbook. A formula whose function isn't in JeffCrunch yet keeps the result the file stored.
- **Sorting, filtering, tables, and pivot tables** (made, laid out, refreshed, and read with GETPIVOTDATA), with a sort or filter kept in the file.
- **Charts, pictures, shapes, and text boxes** (with text that can run up or down the box), made and changed in the sheet, **equations**, **objects** from JeffWrite and JeffDeck (shown as the picture they saved, and opened in their own program), **notes and links**, and **form controls** (check boxes, option buttons, drop-downs, list boxes, spin buttons, scroll bars, buttons, labels, and group boxes) that are shown, work through the cell they are linked to without macros, and can be inserted.
- **Protection** of a sheet or the workbook, with or without a password, and password-protected files (`.xlsx`, `.xls`, and `.ods`) opened; an `.xlsx` can be saved with a password.
- **Print and export** to paper or PDF, with page setup, page breaks, headers and footers, and a preview. **Pack and Go** puts a workbook with its pictures in one package for another computer.
- **Workbook files.** Opens `.xlsx`, `.xlsm`, the older `.xls`, OpenDocument `.ods` and `.fods`, and text files of values (`.csv`, `.tsv`, and `.txt`, asking how their columns are read); saves `.xlsx`, and `.xls` and `.ods` copies (saying first what the file can't hold). A workbook opened from anything but `.xlsx` or `.xlsm` is saved as a new `.xlsx` file by default, and a workbook's macros are kept and never run. What JeffCrunch doesn't show or edit yet is kept and saved back as the file had it.

### Not yet in the beta

Making and changing conditional format rules and data validation rules (the ones a workbook has are shown and kept); making what-if data tables (the ones a workbook has are worked out); and a few functions that JeffCrunch does not have yet. Help covers what JeffCrunch does today, and [docs/jeffcrunch.md](docs/jeffcrunch.md) says where it stands.

## Privacy

The full text is the [JeffOffice privacy notice](https://www.jeffoffice.com/privacy). In short:

- **Your files stay on your computer.** JeffOffice has no account and no cloud storage, and never sends your files, their names, or what you type, unless you ask for it (for example, Translate opens LibreTranslate in your browser with the text you selected).
- **Usage statistics and crash reports.** Windows setup, or the first app you start, asks whether to send them; the box starts ticked. It's one choice for all four apps, and you can change it anytime in File > Options in any of them, or turn it off for good by setting the environment variable `JP_NO_TELEMETRY` (any value). When it's on, each app sends once a day while in use (and once more the day it's updated): a random install number (it says nothing about you or your computer, and every app sends the same one), which app it is, its version, your operating system and its version, your computer's language, how many times it was started, and how many times each command was used, including which kinds of files were opened and saved (for example, `.pub` or `.xlsx`). After a crash, the next start sends where the program stopped (program file names and numeric positions), the kind of failure, and the day. The collector, [server/telemetry](server/telemetry), runs on Cloudflare, which stores the records in its Eastern North America region; it doesn't keep or log IP addresses, and it deletes everything after 24 months. File > Options shows your install number: send it to info@jeffoffice.com, before you turn statistics off, to have your records deleted.
- **Update check.** Each app asks GitHub for new versions when it starts (you can turn that off in File > Options). On Windows, the update installs the whole suite; elsewhere it opens the release page.
- **Only when you ask:** Online Pictures sends your search words to Openverse or Wikimedia Commons; ISBN barcodes download the ISBN Agency's range table; PDF/X export downloads a color profile from the European Color Initiative; Send Feedback opens a GitHub issue page filled in with the app, version, and system. Each of those services sees your IP address.

## Help

Help is built into each app (press F1). JeffPub's is also published to the project's [wiki](https://github.com/JeffOffice/jeffoffice/wiki). The topics are the Markdown files in [resources/help/en](resources/help/en) (JeffDeck's in its `deck` folder, JeffWrite's in `write`, and JeffCrunch's in `crunch`). Edit them there, not on the wiki: every push to `main` replaces the wiki's pages with JeffPub's. See [docs/help-wiki.md](docs/help-wiki.md).

## Languages

All four apps, and their Help, are in American English (also United Kingdom, Canada, and Australia), German, Spanish (also Spain), French, Italian, Dutch, Portuguese (Brazil and Portugal), Russian, Indonesian, and Ukrainian. They follow your computer's language, or the one chosen in File > Options > General. The translations are in [translations](translations/README.md).

## Building and testing

Build with CMake and Qt 6 (`cmake -S . -B build -G Ninja`, then `ninja -C build <targets>`). Two settings keep rebuilds short, and both are plain CMake that works with GCC, MinGW, and clang:

- **Precompiled headers** (`-DJO_PRECOMPILE_HEADERS=OFF` turns them off). The Qt and standard headers that most files include are compiled once, in [cmake/precompile.cmake](cmake/precompile.cmake). With a compiler cache, set `sloppiness = pch_defines,time_macros` in its configuration so that files built with a precompiled header are still cached.
- **Split test files.** The big test programs are in parts of about 2,000 lines each (`tests/write/tst_write.cpp` with `tst_write_02.cpp` and on, and the same for the flow, JeffPub file, and JeffCrunch edit and print tests). A part holds the test functions of one class, which is declared in the `.h` beside it, so a change rebuilds one part.

Run one test program with `./writetests`, one test function with `./writetests nameOfTheFunction`, and the list of functions with `./writetests -functions`. Tests must run with `QT_QPA_PLATFORM=offscreen` and a temporary `HOME` and `XDG_CONFIG_HOME`.

The app-check programs (`pubchecks`, `deckchecks`, `writechecks`, and `crunchchecks`) can run one part of the commands: `JO_APPCHECK_SHARD=2/4 ./crunchchecks everyCommandOnABlankDocument everyCommandOnADocumentFromAFile commandsNeverRun` runs the second of four parts. Commands are divided by family (the name up to its last dot), so every command is checked in exactly one part. [tools/gate.sh](tools/gate.sh) runs the whole set of builds, checks, and tests, with the four parts of each app-check program side by side.

## Built with

- **C++17** and **Qt 6** (Widgets and Graphics View), built with **CMake**
- Qt provides the cross-platform UI, the rich-text layout engine, PDF output, and native printing on Windows, macOS, and Linux.

## License

Copyright © 2026 JeffOffice LLC.

JeffOffice, with JeffPub, JeffDeck, JeffWrite, and JeffCrunch, is free software under the [GNU General Public License v3.0](LICENSE), with the [Additional Terms](ADDITIONAL-TERMS.md) that section 7 of the license allows. You may use, study, change, and share it. If you distribute a modified version, you must share its source under the same license, mark it as modified, and give it your own name.

JeffOffice, JeffPub, JeffDeck, JeffWrite, JeffCrunch, JeffDrive, JeffMail, JeffBase, and the JeffOffice logo are trademarks of JeffOffice LLC; the [trademark policy](https://www.jeffoffice.com/trademarks) says how you may use them. Contributions are welcome under the [contribution guide](CONTRIBUTING.md); report security problems as [SECURITY.md](SECURITY.md) says.

## Legal notices

**No affiliation with Microsoft.** JeffOffice and its apps, JeffPub and JeffDeck, are independent, community-made programs. They are not Microsoft products. It is not affiliated with, authorized, sponsored, endorsed, licensed, or supported by Microsoft Corporation or any of its subsidiaries. Microsoft has not reviewed or approved this project. Do not contact Microsoft for help with JeffOffice, and do not contact this project for help with Microsoft products.

**Trademarks.** Microsoft, Microsoft Publisher, Microsoft PowerPoint, Microsoft 365, Office, Windows, Arial, Times New Roman, Calibri, Georgia, and the other Microsoft product and font names mentioned in this project are trademarks or registered trademarks of Microsoft Corporation or of their respective owners, in the United States and other countries. Qt is a trademark of The Qt Company Ltd. Linux is a registered trademark of Linus Torvalds. All other trademarks belong to their owners. This project uses these names only to describe compatibility, for example that JeffPub can open files created by Microsoft Publisher and JeffDeck files created by Microsoft PowerPoint. That use does not imply any relationship with, or endorsement by, the trademark owners. "JeffOffice", "JeffPub", "JeffDeck", "JeffWrite", and "JeffCrunch" are names of this project and are not Microsoft names or products.

**No Microsoft code or artwork.** JeffOffice contains no source code, program files, icons, logos, templates, clip art, or fonts from Microsoft. Its apps use their own names, design, and the open-source Lucide icon set. Its templates and sample text are original; the sample business details in them are fictitious. Where a publication asks for a Microsoft font that isn't installed, JeffPub substitutes a freely licensed font with similar metrics, and gives each letter the missing font's own width and pair kerning (measured numbers in `resources/fontwidths.txt` and `resources/fontkerning.txt`, not font data) so lines break where they do in Microsoft Publisher; it does not ship Microsoft fonts.

**File compatibility.** JeffDeck reads and writes presentation files from the published Office Open XML (ECMA-376) and OpenDocument standards and Microsoft's published Open Specifications for the older `.ppt` format. Support for reading `.pub` files is built on the open-source [libmspub](https://wiki.documentfoundation.org/DLP/Libraries/libmspub) and [librevenge](https://sourceforge.net/p/libwpd/librevenge/) libraries, extended through independent analysis of publications the project's contributors created or own. This interoperability work is not based on any confidential Microsoft information. Converting files between programs can change how they look. Always check converted files, and keep your originals.

**No warranty.** JEFFOFFICE IS PROVIDED "AS IS," WITH ALL FAULTS AND WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, AND NON-INFRINGEMENT. TO THE FULLEST EXTENT THE LAW ALLOWS, JEFFOFFICE LLC AND THE AUTHORS AND CONTRIBUTORS ARE NOT LIABLE FOR ANY CLAIM, DAMAGES, DATA LOSS, OR OTHER LIABILITY ARISING FROM THE USE OF THIS SOFTWARE. See sections 15 and 16 of the [GPL](LICENSE) for the full terms.

**Your content.** You are responsible for the text, pictures, and other material you put into your publications and presentations, and for having the rights to use them. Links to online picture libraries are provided for convenience; check each picture's license before you use it.

## Third-party software

JeffOffice includes or downloads these components, each under its own license:

| Component | Use | License |
|---|---|---|
| [Qt 6](https://www.qt.io/) | User interface, text layout, PDF, and printing | LGPL-3.0 |
| [libmspub](https://wiki.documentfoundation.org/DLP/Libraries/libmspub) (modified) | Reading `.pub` files | MPL-2.0 |
| [librevenge](https://sourceforge.net/p/libwpd/librevenge/) (modified) | Document interfaces and OLE2 streams | MPL-2.0 or LGPL-2.1+ |
| [Hunspell](https://hunspell.github.io/) | Spelling checker | MPL-1.1, GPL-2.0+, or LGPL-2.1+ |
| English dictionaries: US, Canada, and Australia ([SCOWL](http://wordlist.aspell.net/)), United Kingdom | Spelling | SCOWL license; LGPL (United Kingdom) |
| English hyphenation patterns (American and British) | Hyphenation | BSD-style |
| [WordNet](https://wordnet.princeton.edu/) thesaurus | Synonyms | WordNet license |
| Spanish dictionaries (21 regions) and hyphenation patterns | Spelling, hyphenation | GPL-3.0+, LGPL-3.0+, or MPL-1.1+ |
| French dictionary ([Grammalecte](https://grammalecte.net/)) and hyphenation patterns | Spelling, hyphenation | MPL-2.0; patterns LGPL |
| German dictionary ([igerman98](https://www.j3e.de/ispell/igerman98/)) and hyphenation patterns | Spelling, hyphenation | GPL-2.0 or GPL-3.0; patterns LGPL-2.0+ |
| Italian dictionary and hyphenation patterns | Spelling, hyphenation | GPL-3.0; patterns LGPL |
| Dutch dictionary and hyphenation patterns ([OpenTaal](https://www.opentaal.org/)) | Spelling, hyphenation | BSD (revised) or CC BY 3.0 |
| Brazilian Portuguese dictionary and hyphenation patterns ([VERO](http://pt-br.libreoffice.org/projetos/projeto-vero-verificador-ortografico/)) | Spelling, hyphenation | LGPL-3.0 or MPL |
| European Portuguese dictionary and hyphenation patterns | Spelling, hyphenation | GPL-2.0+ |
| Russian dictionary | Spelling | BSD-style |
| Indonesian dictionary ([hunspell-id](https://github.com/shuLhan/hunspell-id)) and hyphenation patterns | Spelling, hyphenation | LGPL-3.0 |
| Ukrainian dictionary ([dict_uk](https://github.com/brown-uk/dict_uk)) and hyphenation patterns | Spelling, hyphenation | MPL-1.1; patterns GPL-2.0+ |
| [FFmpeg](https://ffmpeg.org/) 7.1 libraries, as built for Qt Multimedia (JeffDeck's packages only) | Playing the movies and sounds in JeffDeck | LGPL-2.1+ |
| [Lucide](https://lucide.dev/) icons and their search keywords | Interface icons and Insert > Icons | ISC |
| Open fonts | Fonts and substitutes | SIL Open Font License, GUST Font License, Bitstream Vera, GPL v2 with font exceptions (Liberation Sans Narrow); see `resources/fonts/README.md` |
| [zlib](https://zlib.net/) | Compression (when the system has none) | zlib license |
| [PDFium](https://pdfium.googlesource.com/pdfium/), built by [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries) | Placing PDF pages | BSD-3-Clause, parts Apache-2.0; the build MIT |
| Built into PDFium: [FreeType](https://freetype.org/), [HarfBuzz](https://harfbuzz.github.io/), [ICU](https://icu.unicode.org/), [Little CMS](https://www.littlecms.com/), [libjpeg-turbo](https://libjpeg-turbo.org/), [OpenJPEG](https://www.openjpeg.org/), [libpng](http://www.libpng.org/pub/png/libpng.html), [zlib](https://zlib.net/), [Abseil](https://abseil.io/), Anti-Grain Geometry 2.3, [dragonbox](https://github.com/jk-jeon/dragonbox), [fast_float](https://github.com/fastfloat/fast_float), [simdutf](https://github.com/simdutf/simdutf), [Highway](https://github.com/google/highway), [LLVM libc](https://libc.llvm.org/) | Fonts, text, color, and pictures in PDF pages | FreeType License; Old MIT; Unicode License v3; MIT; IJG and BSD-3-Clause; BSD-2-Clause; PNG Reference Library License v2; zlib; Apache-2.0; AGG 2.3 license; Apache-2.0 with LLVM Exceptions or BSL-1.0; MIT; MIT; Apache-2.0; Apache-2.0 with LLVM Exceptions |
| [MinGW-w64](https://www.mingw-w64.org/) runtime (Windows) | C++ runtime DLLs | GPL-3.0 with the [GCC Runtime Library Exception](https://www.gnu.org/licenses/gcc-exception-3.1.html); winpthreads MIT |
| [Inno Setup](https://jrsoftware.org/isinfo.php) (Windows) | Installer | [Inno Setup License](https://jrsoftware.org/files/is/license.txt) |
| [ICU](https://icu.unicode.org/) (in PDFium; with Qt in the Linux packages) | Unicode text support | Unicode License v3 |
| [LibreTranslate](https://libretranslate.com/) | Translate opens it in the browser; not bundled | AGPL-3.0 |
| [PSO Coated v3](https://www.eci.org/) color profile, from the European Color Initiative | The printing condition in PDF/X-4 files; downloaded from ECI the first time you make one (after asking); not bundled | ECI's terms: free to use and embed in PDFs, not to pass on |
| [International ISBN Agency](https://www.isbn-international.org/range_file_generation) range table | Placing the hyphens in ISBNs from every country; downloaded from the agency when you make an ISBN barcode, monthly at most; not bundled | The agency's terms (it doesn't allow republishing the table) |

The dictionaries come unchanged from the [LibreOffice dictionaries project](https://github.com/LibreOffice/dictionaries); each language's authors, license, and license text are in [resources/dict](resources/dict/README.md). The OpenDocument standard's RELAX NG schemas (version 1.2) are in [third_party/odf_schema](third_party/odf_schema), unchanged, with their notice; only the tests use them, and they are not part of any package. Changes made to libmspub and librevenge are listed in [third_party/README.md](third_party/README.md). PDFium's license texts, and those of the libraries built into it, are in [third_party/pdfium/licenses](third_party/pdfium/licenses) and ship with the program (in its `licenses/pdfium` folder; on Linux in `/usr/share/doc/jeffoffice/pdfium`). The same goes for FFmpeg, which JeffDeck's packages carry for its movies and sounds: its notice (what it is and where its source is) and the LGPL-2.1 text are in [third_party/ffmpeg/licenses](third_party/ffmpeg/licenses), and ship in `licenses/ffmpeg` (on Linux in `/usr/share/doc/jeffoffice/ffmpeg`).
