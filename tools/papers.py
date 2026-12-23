#!/usr/bin/env python3
"""Sample documents for Foolscap (all original), as rich text. mksdimg.py
puts them on the card; tests/host/test_foolscap.c opens them too:
tools/papers.py DIR"""
import os
import re
import sys

HEAD = r"""{\rtf1\ansi\ansicpg1252\deff0\uc1
{\fonttbl{\f0\froman Times New Roman;}{\f1\froman Georgia;}{\f2\fswiss Arial;}{\f3\fswiss Verdana;}{\f4\fmodern Courier New;}}
{\colortbl;\red176\green32\blue32;\red192\green96\blue16;\red32\green122\blue56;\red32\green72\blue184;\red112\green48\blue160;\red112\green112\blue120;\red192\green40\blue128;\red255\green242\blue122;\red182\green242\blue176;\red255\green196\blue220;}
{\stylesheet{\s0 Normal;}{\s1 Title;}{\s2 heading 1;}{\s3 heading 2;}{\s4 Quote;}}
{\*\listtable{\list{\listlevel\levelnfc23}\listid1}{\list{\listlevel\levelnfc0}\listid2}{\list{\listlevel\levelnfc0}\listid3}}
{\*\listoverridetable{\listoverride\listid1\ls1}{\listoverride\listid2\ls2}{\listoverride\listid3\ls3}}
\paperw11906\paperh16838\margl%d\margr%d\margt%d\margb%d
%s"""
KINDS = {"body": r"\sa160 \f0\fs24 ", "title": r"\s1\qc\sa160 \f2\fs48\b ", "h1": r"\s2\sa160 \f2\fs36\b ", "h2": r"\s3\sa160 \f2\fs28\b ",
         "quote": r"\s4\li720\sa160 \f0\fs24\i ", "bullet": r"\li480\fi-360\ls1 \f0\fs24 ", "num": r"\li480\fi-360\ls2 \f0\fs24 ",
         "just": r"\qj\sa160 \f1\fs24 ", "right": r"\qr \f0\fs24 ", "tight": r"\f0\fs24 ", "centre": r"\qc\sa160 \f0\fs24 ", "code": r"\li720 \f4\fs20 "}


def rich(s):
    """*bold*, _italic_, and {cf4 colours} to RTF."""
    s = s.replace("\\", "\\\\")
    s = re.sub(r"\{(\w+) ([^}]*)\}", lambda m: "\x01\\%s %s\x02" % (m.group(1), m.group(2)), s)
    s = re.sub(r"\*([^*]+)\*", r"\\b \1\\b0 ", s)
    s = re.sub(r"_([^_]+)_", r"\\i \1\\i0 ", s)
    s = s.replace("\x01", "{").replace("\x02", "}").replace("\t", r"\tab ")
    return "".join(c if ord(c) < 128 else r"\u%d ?" % ord(c) for c in s)


def picture(name, w, h):
    """One of art/papers, w by h points."""
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "papers", name), "rb") as f:
        d = f.read().hex()
    return r"{\pict\jpegblip\picwgoal%d\pichgoal%d" % (w * 20, h * 20) + "\n" + "\n".join(d[i:i + 128] for i in range(0, len(d), 128)) + "}"


def paper(paras, margin=72, numbers=True):
    m = margin * 20
    out = [HEAD % (m, m, m, m, r"{\footer\qc\chpgn\par}" if numbers else "")]
    for kind, text in paras:
        brk = kind.startswith("^")
        out.append(r"{\pard\plain" + (r"\pagebb" if brk else "") + KINDS[kind.lstrip("^")] + (text if text.startswith(r"{\pict") else rich(text)) + r"\par}")
    return ("\n".join(out) + "\n}\n").encode("ascii")


def welcome():
    return paper([
        ("title", "Welcome to Foolscap"),
        ("centre", "_A word processor for Ninefold_"),
        ("body", "This is a real document: change it, spoil it, and choose Undo as often as you like. The page on the screen is the page that prints."),
        ("h1", "Things to try"),
        ("num", "Double-click a word, or click three times for a whole paragraph."),
        ("num", "Make it *bold*, _italic_, {ul underlined}, {strike struck out}, {cf1 red}, {cf4 blue} or {highlight8 highlighted}."),
        ("num", "Choose _Title_ or _Heading_ from the menu at the left of the tool bar."),
        ("num", "Press Return twice to finish a list like this one."),
        ("h1", "Lists"),
        ("bullet", "Tab moves an item in, and Shift-Tab moves it out again."),
        ("bullet", "Backspace at the start of an item takes its bullet away."),
        ("body", ""),
        ("h1", "Filled out to both edges"),
        ("just", "Foolscap was a size of paper, a little taller and narrower than the sheets we use now, and it took its name from the watermark that "
                 "papermakers used to put in it: the head of a jester, wearing a cap with bells. This paragraph is justified, so that its lines are all of the same width."),
        ("quote", "The secret of getting ahead is getting the first page out of the way."),
        ("^h1", "On to page two"),
        ("body", "This heading was told to start on a new page. Choose _Page Numbers_ from the Page menu to take away the number at the foot."),
        ("h2", "Pictures"),
        ("body", "Drag a picture file onto the page, choose _Put In a Picture_, or copy something in Paintbox and paste it here. Click a picture and pull its corner to size it; drag it to move it."),
        ("h2", "Taking it with you"),
        ("body", "Documents are saved as rich text (.rtf), which nearly every word processor can open. _Print_ makes a PDF file in the Printouts folder."),
    ])


def letter():
    return paper([
        ("right", "12 Harbour Row"), ("right", "Little Wittering"), ("right", "3 May"), ("body", ""),
        ("body", "Dear Edwin,"),
        ("body", "Thank you for your letter, and for the mouse, which arrived in good condition. We were all very touched, although Mother has asked me to say that a card would have been enough."),
        ("body", "The garden is coming on. Bramble has taken the bottom bed by the fence and is not to be disturbed before six in the evening. He sends his regards."),
        ("centre", picture("view.jpg", 320, 180)),
        ("centre", "_The view from the boiler house, a little after supper_"),
        ("body", "Will you be coming for the summer? There is a warm place on top of the boiler, and the fish van still calls on *Tuesdays* and *Fridays*."),
        ("body", "With best wishes,"), ("body", ""), ("body", "_Tabitha_"),
    ], numbers=False)


def minutes():
    return paper([
        ("title", "Allotment Society"), ("centre", "Minutes of the spring meeting"),
        ("h1", "Who was there"), ("body", "Mrs Okafor (chair), Mr Lind, Priya, the Dobson twins, and a dog."),
        ("h1", "What was said"),
        ("h2", "The water butt"), ("body", "It leaks. Mr Lind will look at it. Mr Lind said he had already looked at it. {highlight8 It still leaks.}"),
        ("h2", "The show"), ("body", "The marrow class will be judged by *weight* this year and not by _character_. There was some feeling about this."),
        ("h1", "Who will do what"),
        ("num", "Priya: posters, in more than one colour."), ("num", "The twins: tables, and putting them back."), ("num", "Mrs Okafor: the tea urn."), ("num", "The dog: nothing further."),
        ("body", ""), ("body", "The next meeting is on the first Thursday in June."),
    ])


def papers():
    return {"Welcome to Foolscap.rtf": welcome(), "Letter to Edwin.rtf": letter(), "Minutes.rtf": minutes()}


if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    for name, data in papers().items():
        with open(os.path.join(sys.argv[1], name.replace(" ", "_")), "wb") as f:
            f.write(data)
