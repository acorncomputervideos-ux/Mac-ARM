# Ledger: a spreadsheet (0.94)

Original code, `apps/ledger`. A sheet is 26 columns (A to Z) by 500 rows.
There are sample sheets in **Sheets**, in the card's Documents folder.

## Typing

Click a cell and type. Return goes down, Tab goes right, with Shift back
again; the arrow keys move (with Shift they select). Double-click a cell, or
press F2, to change what is in it; Escape leaves it as it was. Numbers may be
typed as `1,234.50`, `£12`, `$12`, `€12`, `12.5%` or `(5)` for a debt.
Begin with `'` to keep something as words.

## Formulas

A formula begins with `=`. While you are typing one, click a cell or drag
over some and their names go in. Cells that use others are worked out again
at once.

| | |
|---|---|
| Sums | `+ - * / ^ %`, brackets, `&` to join words |
| Comparing | `= <> < > <= >=` |
| Cells | `B2`, a block `B2:B9`; `$B$2` stays put when the formula is copied |
| Adding up | `SUM AVERAGE MIN MAX COUNT MEDIAN SUMIF COUNTIF` |
| Choosing | `IF AND OR NOT TRUE FALSE IFERROR LOOKUP` |
| Numbers | `ROUND INT ABS MOD SQRT PI` |
| Words | `LEN LEFT RIGHT UPPER LOWER` |

`LOOKUP(what, where, answers)` finds `what` in one block and gives the cell
in the same place in another. `SUMIF(where, "test", what)` adds up the cells
beside those that pass; a test is a value or such as `">15"`.

Numbers are decimal and exact to six places (0.1 + 0.2 is 0.3), up to about
nine million million; results are rounded to the sixth place. That also means
powers must be whole numbers or a square root, and there are no
trigonometric functions.

When something is wrong the cell says so: `#DIV/0!`, `#VALUE!` (words where a
number should be), `#NAME?`, `#REF!` (the cell has gone), `#NUM!` (too
large), `#N/A` (not found), `#LOOP!` (it depends on itself), `#ERROR!` (not a
formula).

## Changing the sheet

- **Edit** has Undo and Redo for everything (up to 64 changes), Cut, Copy,
  Paste, Fill Down, Fill Right and Fill Series (1, 2, 3; Monday, Tuesday).
  Copied formulas follow their new place. Other programs get the values with
  tabs between, and tables copied from them paste into cells.
- **Cells** puts rows and columns in or takes them out, sorts (by the
  selection's first column clicked, or the whole table if one cell is
  selected), and adds up the numbers above or beside.
- **Look** and the buttons: how numbers are shown, bold, left, middle and
  right, and colours.
- Drag the line between two column letters to make a column wider;
  double-click it to fit.
- The foot of the window shows the sum, average and count of what is
  selected.

## Charts

Select a table and choose bars, lines or a pie from **Chart**. Words down the
first column name the points and words along the top name the sets; a first
column that only counts (years, say) is used as names too. The chart follows
the numbers, and can be dragged out of the way. A sheet has one chart: at
most six sets of sixty points.

## Files

Sheets are saved as text, one line for each cell. **Save Values as CSV**
writes a comma-separated file that other spreadsheets read, and Ledger opens
those (commas, semicolons or tabs): double-click a `.csv` file in the Finder.
It does not open or write Excel files.

## Testing

`test_ledger` checks each function, very long chains of formulas, moving,
sorting, undo, and damaged files; `test_ledger.py` makes random sheets and
compares every cell with Python's `decimal`, before and after rows and
columns are put in.
