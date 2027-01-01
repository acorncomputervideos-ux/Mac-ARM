# Tinker: make your own applications, on Ninefold

New in 1.0 (`apps/tinker`; an original program and an original language).
Tinker makes real applications without another computer: draw the window, type
what its parts do in short English-like lines, press **Run**, and choose
**Save as Application**. What comes out has its own icon, opens with a
double-click in the Finder, and needs neither Tinker nor anything else.

![Making an app in Tinker](media/ninefold-tinker.png)

## Your first app, in two minutes

1. Open **Tinker** (in Applications). Click **Button** on the left, then click
   in the window called My App.
2. Type `Press me`: the button says so.
3. Double-click the button. Tinker writes `on click button1` and `end` and puts
   you between them. Type `message "Hello!"`.
4. Press **Run** (⌘R) and click your button. Close its window to go back.
5. Choose **Save as Application** and give it a name.

The **Examples** menu has ten whole apps to run, read and change: Hello, Split
the Bill, Shopping List, Stopwatch, Little Quiz, Doodle, Piano, Catch the
Mouse, Bat and Ball, and Weather.

## Design

Twelve kinds of thing: button, words, field, text box, tick box, pop-up, list,
slider, bar, picture, box and oval. Pull a thing to move it, its handles to
size it (places snap to every four dots); the arrow keys move it by one, with
Shift by ten. The panel on the right has everything about it: its name, words,
place, letters, colours, whether it shows. **What It Does** goes to its code.
With nothing chosen the panel is about the app: its name, size, background,
icon and pages. An app can have up to 99 **pages**; `page = 2` turns to one.

## Code

Mistakes are found as you stop typing: the line goes red and the reason is at
the bottom, in plain words. Tinker writes the `end` for you, indents, and
**Tidy** sets it all straight. The list on the right has every word there is,
with an example; click one twice to put it in. `print` writes to the Output
below. Undo (⌘Z) works everywhere, forty steps back.

```
on start                      -- once, at the beginning
  score = 0
end

on click button1              -- also: change, enter, press, drag, release,
  score += 1                  --       double_click, key, choose, quit
  words1.text = "Score {score}"
  if score = 10 then
    play "tada"
    message "You did it!"
  end
end

to double n                   -- your own word
  return n * 2
end

every 1 second                -- again and again; on tick is 30 times a second
  bar1.value += 1
end

menu "Game", "New Game/N", "-", "Help"
```

- **Numbers** are exact decimals: 0.1 + 0.2 is 0.3.
- **Words** go in quotes; what is in `{ }` is worked out and put in. `&` joins.
- **Lists** are `[1, 2, 3]`, counted from 1; `[name: "Ann", age: 30]` has names
  in it, reached with `.name`.
- `if`/`else`, `repeat 10 times`, `repeat while`, `repeat until`,
  `repeat for ever`, `for i = 1 to 10`, `for each x in list`, `break`,
  `continue`, `return`.
- A name set anywhere is known everywhere, unless it was made with `local`.
- `me` is the thing that was clicked. A thing's properties: `x y width height
  right bottom text value colour ink size bold centred visible enabled min max
  items chosen page picture moving name kind`.
- A handler that never ends doesn't hang the computer: Stop and Quit still work.

## Pictures

A small pixel editor with 47 colours and clear, for pictures from 16 to 64 dots
a side; Option-click takes a colour from the picture. **From a File** brings in a
PNG, JPEG, GIF, WebP, SVG or BMP. The first picture is the app's icon. A picture's name is what
the code uses: `cat.picture = "edwin"`, `draw_picture "edwin", 10, 10`.

## Every word

**Talk**

| Like this | What it does |
|---|---|
| `message "Hello!"` | Shows words in a box with an OK button. |
| `name = ask("What's your name?")` | Asks a question and gives the answer that was typed. A second value is an answer to start with. |
| `drink = choose("Which?", "Tea", "Coffee")` | Asks a question with buttons and gives the words on the one that was clicked. |
| `say "Good morning"` | Speaks the words aloud. |
| `print score` | Writes a line in the Output list below your code. Good for finding out what is going on. |

**Sound**

| Like this | What it does |
|---|---|
| `play "chime"` | Plays a sound: ding, pop, boop, chime, tada, buzz, splash, quack, drum or click. |
| `note "C4", 0.5` | Plays a note (or a frequency) on a small synthesizer, for so many seconds. |

**Things**

| Like this | What it does |
|---|---|
| `move ball, 5, 0` | Moves a thing across and down from where it is. |
| `glide ball, 100, 50, 2` | Moves a thing smoothly to a place, taking so many seconds. The program goes on meanwhile. |
| `if touching(ball, bat) then play "pop"` | True when two things overlap. The second may be a thing with copies: any of them counts. |
| `b = touched(ball, brick)` | The first of a thing's copies that the first thing overlaps, or nothing. |
| `distance(cat, mouse)` | How far apart the middles of two things are. |
| `b = make(brick)` | Makes a copy of a thing while the app runs, and gives it to you. Copies do what the first one does. |
| `delete b` | Takes away a copy, or one item of a list: delete names[2] |
| `for each b in copies(brick)` | A list of all the copies of a thing. |
| `in_front ball` | Brings a thing in front of the others. |
| `focus name_box` | Puts the typing place in a field. |

**Draw**

| Like this | What it does |
|---|---|
| `clear "white"` | Wipes the drawing on the window's background. |
| `draw_line 0, 0, 100, 50, red, 3` | A line from one place to another; then a colour and a width. |
| `draw_box 10, 10, 80, 40, blue` | A filled box: left, top, width, height, colour. |
| `draw_frame 10, 10, 80, 40, black, 2` | The outline of a box. |
| `draw_circle 50, 50, 20, green` | A filled circle: the middle, how far to its edge, colour. |
| `draw_text "Hi", 20, 40, black, 24` | Words at a place; then a colour and a size. |
| `draw_picture "cat", 50, 50, 2` | One of your pictures at a place, so many times its size. |
| `colour_at(10, 20)` | The colour of the drawing at a place, as "#ff8000". |
| `ball.colour = rgb(255, 128, 0)` | A colour from red, green and blue, each 0 to 255. |

**Numbers**

| Like this | What it does |
|---|---|
| `random(1, 6)` | A whole number from the first to the second. With a list: one of its items. |
| `round(3.14159, 2)` | The nearest whole number, or so many places after the point. |
| `floor(3.9)` | The whole number below. |
| `ceiling(3.1)` | The whole number above. |
| `abs(-5)` | The number without its minus sign. |
| `sign(-5)` | -1, 0 or 1. |
| `min(a, b)` | The smallest of some numbers, or of a list. |
| `max(a, b)` | The largest of some numbers, or of a list. |
| `sqrt(2)` | The square root. |
| `sin(30)` | The sine of an angle in degrees. |
| `cos(60)` | The cosine of an angle in degrees. |
| `angle(dx, dy)` | The direction of a move across and down, in degrees: 0 is right, 90 is down. |
| `sum(prices)` | All the numbers of a list added up. |
| `number(age_box.text)` | Words as a number, or nothing if they aren't one. |
| `fixed(4.5, 2)` | A number as words, always with so many places: 4.50 |

**Words**

| Like this | What it does |
|---|---|
| `length(name)` | How many letters words have, or how many items a list has. |
| `upper("hello")` | In capitals. |
| `lower("HELLO")` | In small letters. |
| `trim(answer)` | Without the spaces at both ends. |
| `part("Ninefold", 1, 4)` | The letters (or a list's items) from one place to another; to the end if you leave that out. |
| `find("fold", "Ninefold")` | Where the first is in the second, words or a list: 1 on, or 0 if it isn't there. |
| `replace(text, "cat", "dog")` | The words with one thing changed for another everywhere. |
| `split("a,b,c", ",")` | Cuts words into a list at each comma (or whatever you say; at spaces if you don't). |
| `join(names, ", ")` | Puts a list's items together as words, with something between. |
| `starts_with(name, "Mc")` | True when the first words start with the second. |
| `code("A")` | A letter's number (65). |
| `letter(65)` | The letter with that number (A). |
| `words(42)` | Anything as words. |

**Lists**

| Like this | What it does |
|---|---|
| `add "Edwin" to cats` | Puts something at the end of a list. |
| `insert cats, 1, "Edwin"` | Puts something in a list at a place. |
| `sort(scores)` | The list in order. For a list of lists, say what to sort by: sort(people, "age") |
| `reverse(sort(scores))` | The list (or words) back to front. |
| `shuffle(cards)` | The list in any old order. |
| `b = copy(a)` | A list like this one, that can be changed by itself. |
| `names(person)` | The names in a list such as [name: "Ann", age: 30]. |
| `has(person, "age")` | True when a list has something with that name. |

**Keep**

| Like this | What it does |
|---|---|
| `save "best", score` | Keeps a value for the next time the app runs. Lists too. |
| `best = load("best", 0)` | The value kept with save, or the second one if there is none yet. |
| `t = read_file(path)` | All the words in a file, or nothing if it isn't there. |
| `write_file path, text` | Puts words in a file, in place of what was there. |
| `path = pick_file()` | Asks which file to open, and gives where it is, or nothing. |
| `path = name_file("Notes")` | Asks what to call a new file and where to put it. |
| `for each f in files("Documents")` | The names of the files in a folder of the disk. |

**Internet**

| Like this | What it does |
|---|---|
| `page = fetch("https://example.com/")` | What a web address answers, as words, or nothing. (fetch_error() says why.) A second value is sent to it. |
| `message fetch_error()` | What went wrong with the last fetch. |
| `data = from_json(page)` | The lists and names inside words that a web service sent, or nothing. |
| `to_json(person)` | A list as words in the form web services use. |

**Time**

| Like this | What it does |
|---|---|
| `wait 0.5 seconds` | Stops for a while. (Use every, or on tick, for things that keep going.) |
| `timer()` | Seconds since the app started. |
| `now()` | The time, such as 14:05. |
| `today()` | The date, such as 23 December 2026. |
| `clock().hour` | The date and time in pieces: year, month, day, weekday, hour, minute, second. |

**App**

| Like this | What it does |
|---|---|
| `if key_down("left") then move bat, -5, 0` | True while a key is held: a letter, or left, right, up, down, space, return, shift. |
| `quit` | Ends the app. |

## How it works

- `lang.c` holds the values (exact decimals, counted words and lists), `code.c`
  turns the code into steps for a small stack machine and runs them, `words.c`
  has the words, `project.c` the things and the project's file (plain text,
  type `TkPr`), `player.c` runs an app in its window, `appfile.c` writes the
  application, and `tinker.c` is the maker.
- A saved application is Tinker's own program with the project in a `TINK`
  resource, an icon, and its own name and creator: about 0.4 MB. When it finds
  that resource it goes straight to the player.
- What `save` keeps is in a file in Preferences named after the app: *Name* Data.
- `test_tinker` checks the language and every example in the list of words, plays all ten examples, and runs thousands
  of damaged programs and project files under the address and undefined
  behaviour sanitizers.
- Limits: 8 menus of 24 items, 24 `every` timers, 60 pictures, windows to
  618 x 550, 150,000 letters of code.
