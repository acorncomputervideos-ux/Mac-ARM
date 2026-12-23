# Foolscap: a word processor (0.95)

Original code, `apps/foolscap`. What is on the screen is the page that
prints. There are sample documents in the card's **Papers** folder.

## Writing

Click and type. Double-click takes a word, three clicks a paragraph, and
dragging or Shift extends either. The arrow keys move, with Option by words;
Home and End go to the ends of a line. **Undo** goes back over everything
since the document was opened, up to 2000 changes. Straight quotes become
curly ones unless **Edit > Curly Quotes** is off, and **Put In the Date**
types today's.

The tool bar has the paragraph's style, the font and size, bold, italic and
underline, where the lines go, lists, eight inks and three highlighters. The
menus have the rest.

| | |
|---|---|
| Styles | Body, Title, Heading, Subheading, Quote (Command-0 to 4) |
| Fonts | Serif, Book, Grotesque, Sans, Typewriter, Mono; 9 to 36 points |
| Paragraphs | left, centred, right, justified; three spacings; indents; start on a new page |
| Lists | bullets and numbers; Tab goes in a level, Shift-Tab out; Return on an empty item ends the list |
| Page | A4 or US Letter, four margins, page numbers |

A heading is never left alone at the foot of a page. **Find and Replace**
(Command-F) takes no notice of capitals, and finds curly quotes by straight
ones. The words are counted at the foot of the window: all of them, or
those selected.

Doubtful spellings have a red line under them: [SPELLING.md](SPELLING.md).

## Files

Documents are rich text (`.rtf`), which nearly every word processor opens.
Foolscap opens other programs' rich text and keeps the words, looks, styles
and lists; colours, sizes and fonts become the nearest it has. Pictures,
footnotes and comments are left out, a table's cells come in with tabs
between them, and characters outside the Mac's Western set become `?`. Saving
such a file writes only what Foolscap kept, so use **Save As** to keep the
original. Plain text opens too, and **Save as Plain Text** writes it (UTF-8).
Word's `.docx` files do not open: save them as rich text first.

**Print** makes a PDF in the **Printouts** folder.

A document holds up to 200,000 characters. There are no pictures or tables.

## How it is tested

`tests/host/test_foolscap.c` makes thousands of random changes and undoes
them all, checks every line of the layout, writes rich text and reads it
back the same, and reads damaged files. `test_foolscap.py` takes documents
to and from pandoc and LibreOffice, where those are installed.
