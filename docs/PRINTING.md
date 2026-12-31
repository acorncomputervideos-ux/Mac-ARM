# Printing on paper

Press Room (1.9) finds the printers on your network and prints to them.
Nothing here is a driver for one make: it speaks what nearly every network
printer since about 2012 understands.

## Using it

1. Open **Press Room** in Applications, or **Chooser › Find a Printer…**
2. Choose yours from the list and press **Use This Printer**. (If it does
   not appear, type its address underneath.) **Print a Test Page** shows
   colours, greys, fine lines and letters.
3. From then on **Print** in any program goes there. Press Room opens with
   the pages, and asks how many copies, which pages, the paper, colour or
   black and white, and both sides if the printer can.

*PDF Files Instead*, or "PDF File" in the Chooser, goes back to making PDF
files in Printouts. *Save as PDF* does so once.

Foolscap, the web browser, Galley (PDF files) and Lightbox (pictures) have
Print in their File menus; so do classic Mac programs, by the Print Manager.

## How it works

| Part | Where | What |
| --- | --- | --- |
| Finding | `apps/pressroom/ipp.h`, `md_…` | multicast DNS (RFC 6762) and service discovery (RFC 6763): `_ipp._tcp.local` |
| Talking | `ipp.h`, `ipp_…` | the Internet Printing Protocol 1.1 (RFC 8010, 8011) over HTTP |
| Pages | `ipp.h`, `raster_…` | a PDF file as it is if the printer reads PDF at the size wanted; otherwise pixels, as PWG Raster (PWG 5102.4) or URF |
| Drawing | `apps/galley/page.h` | the PDF drawer Galley uses, 256 rows at a time |
| The queue | `/boot/ninefold/Print Queue` | `src/toolbox/printout.h` and `NFPrintFile` put files there and open Press Room |

`print.to` ("pdf" or "printer") and `print.name` in the settings say what is
chosen; Press Room's own preferences keep where it is.

Programs use `NFPrintOpen`, `NFPrintPage` and `NFPrintClose` for pages they
draw, and `NFPrintFile` for a file; `NFPrinter` gives the printer's name.

## What it does not do

- Printers joined by USB, and old ones that know only their maker's language.
- Encrypted printing (`ipps:`), and printers that ask for a password.
- Tell apart what a printer says it does from what it does: Ninefold's
  pages are checked against `ippeveprinter` from CUPS, with a reader of
  raster files written separately, and not against every make.

## Trying it without a printer

    make BUILD=build-alt/net EXTRA="-DNET_SERIAL -I." build-alt/net/kernel8.img
    ippeveprinter -k -d OUT -p 8631 -f image/pwg-raster "Kitchen Printer"
    python3 tests/pretend/printers.py 10.0.2.2 8631

`tests/pretend/netserial.py` gives the emulated computer a network over its
second serial port. `tests/host/test_ipp.c`, part of `make test`, damages
answers in every way it can think of.
