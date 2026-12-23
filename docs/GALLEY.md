# Galley: a PDF viewer (0.96)

Original code, `apps/galley`. Double-click a PDF file, or choose **File >
Open**. What you print is in the **Printouts** folder, and *Hot off the
Press* in **Documents/Papers** is a sample.

## Reading

| | |
|---|---|
| Turn pages | `<` and `>`, the left and right arrows, or type a number in the box |
| Move about | the up and down arrows, Space, Page Up and Down, Home and End, the scroll bars |
| Larger, smaller | `+` and `-`; Fit Width (Command-1), Whole Page (Command-2), Actual Size (Command-0) |
| Choose words | drag; double-click for a word, three clicks for a line; Shift extends |
| Find | Command-F, Return for the next place, Shift-Return for the one before |
| Links | click one to go there; Command-[ comes back |

Copied words are plain text. A link to the web is only named at the foot of
the window.

## What it shows

Text in the document's own TrueType, CFF and Type 1 fonts, and in Galley's
own outlines when a document brings none; shapes, dashes and patterns; colour
ramps along a line and between circles; see-through colours, blend modes and
soft masks; pictures, JPEG, fax and uncompressed; filled-in forms and notes.

It does not show:

- files locked with a password, or encrypted at all: it says so;
- JPEG 2000 and JBIG2 pictures, which are grey boxes;
- mesh shadings (types 4 to 7);
- inks as a press would print them: CMYK colours use the simple formula, so
  they look brighter than in some other programs.

Files may be up to 30 MB and 5,000 pages. A very large page is shown only as
big as there is memory for. A page that takes longer than 20 seconds is left
half drawn.

## How it is tested

`tests/host/test_galley.py` makes PDF files with our own code, and with
LibreOffice, Ghostscript and Pillow where those are installed. It compares
each page with Poppler's drawing of it and the words with Poppler's (CMYK
pictures are not compared), and opens 40 damaged copies of each file under
the address sanitizer.
