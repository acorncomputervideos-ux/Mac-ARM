#!/usr/bin/env python3
"""Sample boxes for Shoebox (all original): files of the kind apps/shoebox/core.c
reads. mksdimg.py puts them on the card; tests/host/test_shoebox.c reads
them too:  tools/shoeboxes.py DIR"""
import os
import sys

SANS, MONO, BOOK, SERIF, GROTESQUE = 3, 4, 2, 20, 21
PLAIN, ROUND, CLEAR, SHADOW = range(4)
RECT, SOFT, OVAL, LINE, STAR, HEART = range(6)
INK, WHITE = 0x202028, 0xffffff


def esc(s):
    return s.strip("\n").replace("\\", "\\\\").replace("\n", "\\n")


class Box:
    def __init__(self):
        self.out = ["Shoebox 1", "", "every card"]

    def script(self, s):
        self.out.append("script " + esc(s))

    def card(self, name, colour, script=""):
        self.out += ["", "card", "name " + name, "colour %06x" % colour]
        if script:
            self.script(script)

    def thing(self, kind, x, y, w, h, text="", name="", script="", style=0, font=SANS, size=14, face=0, mid=0, hidden=0, colour=WHITE, ink=INK):
        self.out += ["%s %d %d %d %d" % (kind, x, y, w, h), "look %d %d %d %d %d %d" % (style, font, size, face, mid, hidden)]
        if name:
            self.out.append("name " + name)
        self.out += ["colour %06x" % colour, "ink %06x" % ink]
        if text:
            self.out.append("text " + esc(text))
        if script:
            self.script(script)

    def label(self, x, y, w, h, text, size=14, **k):
        self.thing("label", x, y, w, h, text, style=k.pop("style", CLEAR), size=size, **k)

    def button(self, x, y, w, text, script, h=32, **k):
        self.thing("button", x, y, w, h, text, script="on click\n" + "\n".join("  " + s for s in script.strip().split("\n")) + "\nend",
                   style=k.pop("style", ROUND), mid=1, colour=k.pop("colour", 0xdfe6f6), **k)

    def picture(self, x, y, w, h, what, **k):
        self.thing("picture", x, y, w, h, what, **k)

    def shape(self, x, y, w, h, style=RECT, pen=1, **k):
        self.thing("shape", x, y, w, h, style=style, size=pen, **k)

    def bytes(self):
        return ("\n".join(self.out) + "\n").encode("mac_roman")


def welcome():
    b = Box()
    # the way on, on every card: things here are behind each card's own
    b.button(555, 380, 75, "Next", "go next with wipe", h=30)
    b.button(10, 380, 75, "Before", "go previous", h=30, name="Before")

    b.card("Hello", 0xfff3d0, "on open\n  hide \"Before\"\n  move \"Duck\" to 90, 300\nend\n\non close\n  show \"Before\"\nend")
    b.shape(0, 270, 640, 100, colour=0x9fd3f5, ink=0x9fd3f5, name="Water")
    b.label(40, 34, 560, 56, "Welcome to Shoebox", 36, font=SERIF, face=1, mid=1, ink=0x8a5a34)
    b.label(90, 104, 460, 110, "A box holds cards. Cards hold words, buttons, pictures and drawings, and any of them can do things when it is clicked."
            "\n\nThis box was made with Shoebox itself. Click the duck!", 18, font=BOOK, mid=1)
    b.picture(40, 245, 100, 100, "duck", name="Duck", script="""
on click
  play "quack"
  repeat 23
    move me by 20, 0
    wait 1 tick
  end
  play "splash"
  say "Quack"
  wait 0.6
  move me to 90, 300
end""")

    b.card("Buttons do things", 0xe4f0e0)
    b.label(40, 24, 560, 40, "Buttons do things", 24, face=1, ink=0x2a6a38)
    b.button(40, 86, 170, "Say Hello", "ask \"What is your name?\"\nif answer is empty then\n  tell \"Hello, whoever you are!\"\nelse\n  tell \"Hello, \" & answer & \"!\"\nend")
    b.label(230, 92, 380, 24, "asks your name and answers you", font=BOOK, size=14)
    b.button(40, 136, 170, "Light", "if colour of \"Lamp\" is yellow then\n  set colour of \"Lamp\" to grey\nelse\n  set colour of \"Lamp\" to yellow\nend\nplay \"click\"")
    b.label(230, 142, 300, 24, "puts the lamp on and off", font=BOOK)
    b.shape(540, 122, 60, 60, OVAL, 2, colour=0x9a9aa4, ink=0x5a5a64, name="Lamp")
    b.button(40, 186, 170, "Count", "add 1 to \"Counter\"\nplay \"pop\"")
    b.label(230, 192, 300, 24, "adds one to the field", font=BOOK)
    b.thing("field", 540, 186, 60, 32, "0", name="Counter", style=PLAIN, size=18, mid=1)
    b.button(40, 236, 170, "Roll", "repeat 8\n  put random(6) into \"Dice\"\n  wait 3 ticks\nend\nplay \"drum\"")
    b.label(230, 242, 300, 24, "throws a die", font=BOOK)
    b.thing("label", 540, 232, 60, 50, "6", name="Dice", style=ROUND, size=24, face=1, mid=1, colour=WHITE)
    b.button(40, 286, 170, "Hide and Seek", "if shown(\"Cat\") then\n  hide \"Cat\"\nelse\n  show \"Cat\"\nend\nplay \"boop\"")
    b.label(230, 292, 300, 24, "is there a cat?", font=BOOK)
    b.picture(535, 292, 70, 70, "cat", name="Cat", hidden=1)

    b.card("Pictures", 0xe8e4f6)
    b.label(40, 24, 560, 40, "Pictures and shapes", 24, face=1, ink=0x5a3a95)
    for i, n in enumerate(("fish", "flower", "tree", "house", "lighthouse", "boat", "sun", "moon", "cloud", "door", "key", "chest", "book")):
        b.picture(45 + i % 7 * 80, 86 + i // 7 * 90, 70, 70, n, script='on click\n  tell "This is the picture called ' + n + '."\nend')
    for i, (st, c) in enumerate(((RECT, 0x2f6fd0), (SOFT, 0x3f9e4d), (OVAL, 0xf08a24), (STAR, 0xf8d648), (HEART, 0xd8342c))):
        b.shape(60 + i * 105, 290, 70, 60, st, 2, colour=c, ink=0x33333c, script="on click\n  repeat 6\n    move me by 0, -4\n    wait 1 tick\n  end\n  repeat 6\n    move me by 0, 4\n    wait 1 tick\n  end\nend")
    b.label(100, 380, 440, 24, "Click any of them. Your own pictures from files work as well.", 12, mid=1)

    b.card("Turning over", 0xfde6e0)
    b.label(40, 24, 560, 40, "Ways to turn to a card", 24, face=1, ink=0xa03a28)
    for i, e in enumerate(("wipe", "slide", "fade", "iris", "blinds")):
        b.button(230, 86 + i * 48, 180, e.capitalize(), "go to \"Make your own\" with " + e, h=36, size=18)

    b.card("Make your own", 0xe2eefb)
    b.label(40, 24, 560, 40, "Make your own", 24, face=1, ink=0x1d4f8e)
    b.label(40, 80, 560, 280, "1.  Choose New Box in the File menu, or click Change It to change this one.\n\n"
            "2.  Pick a tool at the top and draw on the card.\n\n"
            "3.  The panel on the right sets how the chosen thing looks. Its last pop-up, When It Is Clicked, gives it something to do.\n\n"
            "4.  Click Use It to try it. Everything can be undone.\n\n"
            "The Script button shows what a thing does as words, and more can be written there. A list beside it says what one can write.", 14, font=BOOK)
    return b.bytes()


def lamp():
    """The Lost Lamp: a little adventure."""
    b = Box()
    b.script("on restart\n  put false into gotKey\n  put false into gotOil\n  put false into lit\nend")
    sky, dusk = 0xf3c9a0, 0x2a3358

    def scene(name, colour, words, script=""):
        b.card(name, colour, script)

    def dark_lighthouse(x, y, w, h, night, **k):
        """The picture's lamp is lit: a night-coloured box over its beam, a dark one over its glass."""
        b.picture(x, y, w, h, "lighthouse", **k)
        b.shape(x + w * 62 // 100, y + h * 4 // 100, w * 40 // 100, h * 32 // 100, colour=night, ink=night, **k)
        b.shape(x + w * 39 // 100, y + h * 165 // 1000, w * 23 // 100, h * 14 // 100, colour=0x2a3040, ink=0x2a3040, **k)
        b.shape(x + w * 34 // 100, y + h * 285 // 1000, w * 33 // 100, h * 3 // 100, colour=0x333a4c, ink=0x333a4c, **k)   # its balcony, over both

    def words(t, name=""):
        b.label(20, 344, 600, 66, t, 14, font=BOOK, style=ROUND, colour=0xfffdf4, name=name)

    scene("Start", dusk, "", "on open\n  do restart\nend")
    b.shape(0, 300, 640, 120, colour=0x1d2f5e, ink=0x1d2f5e)
    b.picture(470, 40, 80, 80, "moon")
    dark_lighthouse(60, 130, 170, 190, dusk)
    b.label(230, 120, 380, 60, "The Lost Lamp", 48, font=SERIF, mid=1, ink=0xf8e6b0)
    b.label(250, 196, 340, 50, "The lighthouse is dark, and a boat is coming home. Can you light the lamp in time?", 14, font=BOOK, mid=1, ink=0xdde4f4)
    b.button(340, 260, 160, "Begin", 'play "chime"\ngo to "Beach" with iris', size=18, h=38)

    scene("Beach", sky, "")
    b.shape(0, 230, 640, 40, colour=0x5f8fb0, ink=0x5f8fb0)
    b.shape(0, 270, 640, 150, colour=0xecd9ac, ink=0xecd9ac)
    dark_lighthouse(30, 60, 150, 220, sky, script='on click\n  go to "Door" with wipe\nend')
    b.picture(470, 170, 130, 90, "house", script='on click\n  go to "House" with wipe\nend')
    b.picture(270, 270, 60, 60, "flower", script='on click\n  if gotKey then\n    tell "Only the flower now."\n  else\n    put true into gotKey\n    play "ding"\n'
              '    tell "There is a key under the flower. You take it."\n  end\nend')
    words("You are on a beach at sunset. The lighthouse stands to the west, a little house to the east. A single flower grows out of the sand, which is odd.")

    scene("Door", 0xd9d4cc, "")
    b.shape(0, 320, 640, 100, colour=0xb8a888, ink=0xb8a888)
    b.picture(250, 90, 140, 235, "door", script='on click\n  if gotKey then\n    play "click"\n    go to "Lamp Room" with slide\n  else\n    play "drum"\n'
              '    put "The door is locked. It must have a key somewhere." into "Words"\n  end\nend')
    words("The lighthouse door. It is painted blue every spring, by the look of it.", "Words")
    b.button(20, 20, 120, "Beach", 'go to "Beach"')

    scene("House", 0xe6d2b4, "", 'on open\n  put "The keeper\'s house. Nobody is in, but the cat is." into "Words"\nend')
    b.shape(0, 290, 640, 130, colour=0x9a7a54, ink=0x9a7a54)
    b.picture(60, 190, 130, 110, "chest", script='on click\n  if gotOil then\n    put "The chest is empty." into "Words"\n  else\n    put true into gotOil\n    play "tada"\n'
              '    put "Under some old charts there is a can of lamp oil. You take it." into "Words"\n  end\nend')
    b.picture(270, 200, 100, 100, "cat", script='on click\n  put random(3) into n\n  if n is 1 then\n    put "The cat looks at the chest, and then at you." into "Words"\n'
              '  else if n is 2 then\n    put "The cat has seen many keepers come and go." into "Words"\n  else\n    put "Purr." into "Words"\n    say "Purr"\n  end\nend')
    b.picture(450, 210, 90, 80, "book", script='on click\n  tell "The keeper\'s book, the last page:" & newline & "The oil is in the chest. The spare key is where the flower is."\nend')
    words("", "Words")
    b.button(20, 20, 120, "Beach", 'go to "Beach"')

    scene("Lamp Room", dusk, "", 'on open\n  if lit then\n    set colour of "Glow" to yellow\n  else\n    set colour of "Glow" to #3a4468\n  end\nend')
    b.shape(0, 290, 640, 130, colour=0x4a4038, ink=0x4a4038)
    b.shape(210, 60, 220, 220, OVAL, 3, colour=0x3a4468, ink=0x8a8a94, name="Glow", script='on click\n  if not gotOil then\n    play "boop"\n'
            '    put "The great lamp. It is dry: there is no oil in it." into "Words"\n  else\n    put true into lit\n    play "chime"\n    repeat 4\n      set colour of me to orange\n'
            '      wait 0.1\n      set colour of me to yellow\n      wait 0.1\n    end\n    put "It catches! The light sweeps out over the sea." into "Words"\n    wait 1.5\n    go to "Home" with fade\n  end\nend')
    words("A hundred and twelve steps later: the lamp room. The great lamp is dark.", "Words")
    b.button(20, 20, 140, "Down Again", 'go to "Door"')

    scene("Home", 0x3a4a80, "", 'on open\n  move "Boat" to 60, 262\n  repeat 40\n    move "Boat" by 8, 0\n    wait 2 ticks\n  end\n  play "tada"\n  show "End"\n  show "Again"\nend\n\n'
          'on close\n  hide "End"\n  hide "Again"\nend')
    b.shape(0, 290, 640, 130, colour=0x1d2f5e, ink=0x1d2f5e)
    b.shape(120, 95, 460, 26, SOFT, colour=0xf8e6b0, ink=0xf8e6b0)
    b.picture(500, 70, 130, 235, "lighthouse")
    b.picture(10, 205, 100, 110, "boat", name="Boat")
    b.label(40, 20, 440, 60, "The boat is home.", 36, font=SERIF, ink=0xfff6d8, name="End", hidden=1)
    b.button(230, 360, 180, "Play Again", 'go to "Start" with iris', h=36, name="Again", hidden=1)
    return b.bytes()


def quiz():
    b = Box()
    b.script("on right\n  add 1 to score\n  play \"ding\"\n  tell \"Yes!\"\n  go next with slide\nend\n\non wrong\n  play \"buzz\"\n  tell \"No, sorry.\"\n  go next with slide\nend")
    b.card("Quiz", 0x2f4a80, "on open\n  put 0 into score\nend")
    b.label(40, 90, 560, 80, "The Little Quiz", 48, font=SERIF, mid=1, ink=WHITE)
    b.label(120, 190, 400, 50, "Five questions about small things. Change it into a quiz of your own!", 14, font=BOOK, mid=1, ink=0xd8e2f8)
    b.button(240, 270, 160, "Start", "go next with wipe", h=40, size=18)
    for i, (q, right, wrong) in enumerate((
            ("How many legs has a spider?", 1, ("Six", "Eight", "Ten")),
            ("Which planet is nearest to the sun?", 0, ("Mercury", "Venus", "Mars")),
            ("What do bees make?", 2, ("Jam", "Butter", "Honey")),
            ("How many sides has a hexagon?", 1, ("Five", "Six", "Eight")),
            ("Which of these can fly?", 0, ("A duck", "A penguin", "An ostrich")))):
        b.card("Question %d" % (i + 1), (0xfdf0d8, 0xe0f0e4, 0xfde4ec, 0xe2eafc, 0xfff6c8)[i])
        b.label(40, 30, 200, 24, "Question %d of 5" % (i + 1), 14, ink=0x6a6a78)
        b.label(40, 70, 560, 70, q, 24, face=1, mid=1)
        for k, a in enumerate(wrong):
            b.button(200, 160 + k * 60, 240, a, "do right" if k == right else "do wrong", h=44, size=18)
    b.card("The end", 0x3f7a58, "on open\n  put score & \" out of 5\" into \"Score\"\n  if score is 5 then\n    play \"tada\"\n    put \"Every one of them right!\" into \"Said\"\n"
           "  else if score > 2 then\n    put \"Well done.\" into \"Said\"\n  else\n    put \"Another go?\" into \"Said\"\n  end\nend")
    b.label(40, 80, 560, 90, "", 48, font=SERIF, mid=1, ink=WHITE, name="Score")
    b.label(40, 180, 560, 40, "", 24, font=BOOK, mid=1, ink=0xe0f4e6, name="Said")
    b.button(240, 270, 160, "Again", 'go to "Quiz" with iris', h=40, size=18)
    return b.bytes()


def boxes():
    return {"Welcome to Shoebox": welcome(), "The Lost Lamp": lamp(), "The Little Quiz": quiz()}


if __name__ == "__main__":
    for name, data in boxes().items():
        open(os.path.join(sys.argv[1], name + ".box"), "wb").write(data)
