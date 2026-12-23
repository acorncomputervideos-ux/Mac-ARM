#!/usr/bin/env python3
"""Example projects for Tinker (all original), as apps/tinker/project.c
reads them. apps/tinker/resources.py puts them in Tinker's Examples menu;
tests/host/test_tinker.c runs them too:  tools/tinkerings.py DIR"""
import json
import os
import sys


class Project:
    def __init__(self, title, w, h, back="#f4f4f8", pages=1):
        self.out = ["Tinker 1", "  title " + json.dumps(title), "  window %d %d" % (w, h), "  background " + back, "  pages %d" % pages]
        self.pics = []

    def thing(self, kind, name, x, y, w, h, text="", colour="#ffffff", ink="#000000", size=12, look="", page=0, state="", value="0", lo=None, hi=None):
        self.out += ["%s %s" % (kind, name), "  at %d %d" % (x, y), "  size %d %d" % (w, h), "  colour " + colour, "  ink " + ink,
                     "  letters %d %s" % (size, look), "  page %d %s" % (page, state), "  text " + json.dumps(text), "  value %s" % value]
        if lo is not None:
            self.out += ["  min %s" % lo, "  max %s" % hi]

    def button(self, name, x, y, w, h, text, colour="#e4e4ea", **k):
        self.thing("button", name, x, y, w, h, text, colour, look=k.pop("look", "centred"), **k)

    def words(self, name, x, y, w, h, text, size=12, **k):
        self.thing("words", name, x, y, w, h, text, size=size, **k)

    def image(self, name, rows):
        self.pics += ["image %s %d %d" % (name, len(rows[0]), len(rows))] + ["  " + r for r in rows]

    def data(self, code):
        return ("\n".join(self.out + self.pics + ["code"]) + "\n" + code.strip("\n") + "\n").encode("mac_roman")


CAT = [                                 # Edwin: a black cat with a white spot under his chin
    "................", "..0.......0.....", "..00.....00.....", "..000000000.....", "..0p00000p0.....", "..00000l000.....", "...000666000....",
    "....00666000000.", "....0066600000000", "....000000000000", "....000000000000", "....000000000000", "....00.00..00.00", "....00.00..00.00", "....00.00..00.00",
    "................"]
CAT = [(r + "." * 16)[:16] for r in CAT]
CATF = [r.replace("p", "o") for r in CAT]
MOUSE = ["................", "................", "................", "................", "...........33...", "......3333.333..", "....333333333l..",
         "...33333333303..", "..333333333333j.", "..3333333333333.", ".233333333333...", "2..3.3....3.3...", "................", "................", "................",
         "................"]


def big(rows, k=2):
    return ["".join(c * k for c in r) for r in rows for _ in range(k)]


def hello():
    p = Project("Hello", 380, 210)
    p.words("title1", 30, 24, 320, 34, "What is your name?", 24, look="serif")
    p.thing("field", "name_box", 30, 74, 220, 28, "", size=14)
    p.button("greet", 262, 74, 88, 28, "Say Hello", "#5c9cf0")
    p.words("answer", 30, 124, 320, 60, "", 18, ink="#2048b0", look="bold")
    p.image("icon", big(["......6666......", "....66666666....", "...6666666666...", "..666666666666..", "..666066660666..", ".66660666606666.", ".66660666606666.",
                         ".66666666666666.", ".66666666666666.", ".66066666666066.", "..666066660666..", "..666600006666..", "...6666666666...", "....66666666....",
                         "......6666......", "................"]).copy())
    p.pics = [r.replace("6", "j").replace("jx", "j") if r.startswith("  ") else r for r in p.pics]
    return p.data('''
-- The smallest app that is any use: a field, a button and an answer.

on click greet
  if name_box.text = "" then
    answer.text = "I didn't catch that!"
    play "boop"
  else
    answer.text = "Hello, {name_box.text}!"
    say answer.text
  end
end

on enter name_box
  answer.text = "Hello, {name_box.text}!"
  play "chime"
end
''')


def tip():
    p = Project("Split the Bill", 380, 300, "#fff6dc")
    p.words("head", 24, 18, 330, 32, "Split the Bill", 24, look="serif bold", colour="clear")
    p.words("w1", 24, 70, 110, 22, "The bill (£)", 14, colour="clear")
    p.thing("field", "bill", 150, 66, 100, 28, "42.50", size=14)
    p.words("w2", 24, 112, 110, 22, "Tip", 14, colour="clear")
    p.thing("slider", "tip", 150, 110, 150, 24, colour="#f08020", value="10", lo="0", hi="30")
    p.words("tip_words", 310, 112, 60, 22, "10%", 14, colour="clear")
    p.words("w3", 24, 154, 110, 22, "People", 14, colour="clear")
    p.thing("popup", "people", 150, 150, 80, 26, "1\n2\n3\n4\n5\n6\n7\n8", value="2")
    p.words("answer", 24, 204, 330, 70, "", 18, look="bold", colour="clear", ink="#7a3c10")
    p.image("icon", big(["................", "...7777777777...", "...7000770077...", "...7777777777...", "...7000000777...", "...7777777777...", "...7000077777...",
                         "...7777777777...", "...7000000077...", "...7777777777...", "...7777700077...", "...7777777777...", "...77.77.77.7...", "................",
                         "................", "................"]))
    p.pics = [r.replace("7", "6").replace("0", "3") if r.startswith("  ") else r for r in p.pics]
    return p.data('''
to work_out
  total = number(bill.text)
  if total is nothing then
    answer.text = "How much was it?"
    return
  end
  total = total * (1 + tip.value / 100)
  tip_words.text = "{tip.value}%"
  answer.text = "£{fixed(total, 2)} in all.{newline}£{fixed(total / people.value, 2)} each."
end

on start
  work_out
end

on change          -- whatever it was that changed
  work_out
end
''')


def shopping():
    p = Project("Shopping List", 340, 380, "#e8f4e4")
    p.words("head", 20, 14, 300, 30, "Shopping", 24, look="serif bold", colour="clear", ink="#1c4c1c")
    p.thing("field", "new_item", 20, 52, 214, 28, "", size=14)
    p.button("add_it", 244, 52, 76, 28, "Add", "#90dc70")
    p.thing("list", "things", 20, 92, 300, 224, "", size=14)
    p.button("got_it", 20, 332, 110, 28, "Got It")
    p.button("clear_all", 210, 332, 110, 28, "Clear All")
    p.image("icon", big(["................", "................", "00..............", "..0.............", "..0000000000000.", "...0oooooooooo0.", "...0oooooooooo0.",
                         "...0oooooooooo0.", "....0oooooooo0..", "....0000000000..", "....0...........", "....0000000000..", ".....00....00...", ".....00....00...",
                         "................", "................"]))
    return p.data('''
-- save and load keep the list until the next time.
list = load("list", [])

to show
  things.items = list
  save "list", list
end

to add_item
  if trim(new_item.text) = "" then return
  add trim(new_item.text) to list
  new_item.text = ""
  show
  play "pop"
end

on start
  show
  focus new_item
end

on click add_it
  add_item
end

on enter new_item
  add_item
end

on click got_it
  if things.value = 0 then
    message "Click something in the list first."
  else
    delete list[things.value]
    show
    play "ding"
  end
end

on click clear_all
  if choose("Clear the whole list?", "Cancel", "Clear") = "Clear" then
    list = []
    show
  end
end
''')


def stopwatch():
    p = Project("Stopwatch", 300, 190, "#33333b")
    p.words("dial", 20, 30, 260, 64, "0.0", 48, look="bold centred", colour="#33333b", ink="#90dc70")
    p.button("go", 40, 126, 100, 34, "Start", "#50b848", size=14)
    p.button("zero", 160, 126, 100, 34, "Zero", "#8c8c98", size=14)
    p.image("icon", big(["......000.......", ".......0...0....", "....000000.00...", "...0666666000...", "..066660666600..", ".06666606666660.", ".06666606666660.",
                         ".06666606666660.", ".06666600066660.", ".06666666666660.", ".06666666666660.", "..066666666660..", "...0666666660...", "....00000000....",
                         "................", "................"]))
    return p.data('''
going = false
before = 0

on click go
  if going then
    before = before + timer() - began
    go.text = "Start"
    go.colour = "#50b848"
  else
    began = timer()
    go.text = "Stop"
    go.colour = red
  end
  going = not going
  play "click"
end

on click zero
  before = 0
  began = timer()
  dial.text = "0.0"
end

every 0.1 seconds
  if going then
    t = before + timer() - began
    minutes = t div 60
    seconds = fixed(t mod 60, 1)
    if minutes > 0 then dial.text = "{minutes}:{seconds}" else dial.text = seconds
  end
end
''')


def bricks():
    p = Project("Bat and Ball", 480, 400, "#102860")
    p.words("score_words", 12, 8, 220, 22, "Score 0", 14, look="bold", colour="clear", ink="#fcf080")
    p.words("lives_words", 330, 8, 140, 22, "Lives 3", 14, look="bold", colour="clear", ink="#fcf080")
    p.thing("box", "brick", 14, 40, 40, 14, colour="#f07060", state="hidden")
    p.thing("box", "bat", 200, 372, 80, 10, colour="#f8d020")
    p.thing("oval", "ball", 234, 356, 12, 12, colour="#ffffff")
    p.words("sign", 90, 200, 300, 60, "Click, or press space, to serve", 18, look="centred", colour="clear", ink="#ffffff")
    p.image("icon", big(["xxxxxxxxxxxxxxxx", "x9999x9999x9999x", "x9999x9999x9999x", "xxxxxxxxxxxxxxxx", "xxxeeeexeeeexxxx", "xxxeeeexeeeexxxx", "xxxxxxxxxxxxxxxx",
                         "xxxxxxxxxxxxxxxx", "xxxxxxxxx66xxxxx", "xxxxxxxxx66xxxxx", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "xxxxjjjjjjjxxxxx", "xxxxjjjjjjjxxxxx",
                         "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx"]).copy())
    p.pics = [r.replace("x", "v") if r.startswith("  ") else r for r in p.pics]
    return p.data('''
-- A whole game. The bricks are copies of one hidden brick.
colours = ["#f07060", "#f8a850", "#f8d020", "#50b848", "#3c80e8"]
menu "Game", "New Game/N", "-", "Best Score"

to build
  for each b in copies(brick)
    delete b
  end
  for row = 1 to 5
    for col = 0 to 10
      b = make(brick)
      b.x = 14 + col * 41.4
      b.y = 24 + row * 18
      b.colour = colours[row]
      b.points = (6 - row) * 10
    end
  end
end

to show
  score_words.text = "Score {score}"
  lives_words.text = "Lives {lives}"
end

to new_game
  score = 0
  lives = 3
  build
  show
  wait_for_serve
end

to wait_for_serve
  playing = false
  sign.visible = true
end

to serve
  if playing then return
  playing = true
  sign.visible = false
  dx = random([-3, 3])
  dy = -5
end

on start
  new_game
end

on choose "New Game"
  new_game
end

on choose "Best Score"
  message "The best score so far is {load("best", 0)}."
end

on press
  serve
end

on key "space"
  serve
end

on tick
  if key_down("left") then bat.x -= 9
  if key_down("right") then bat.x += 9
  if mouse_x <> last_mouse then bat.x = mouse_x - 40
  last_mouse = mouse_x
  bat.x = max(0, min(bat.x, width - bat.width))
  if not playing then
    ball.x = bat.x + 34
    ball.y = bat.y - 14
    return
  end

  move ball, dx, dy
  if ball.x < 0 or ball.right > width then
    dx = -dx
    ball.x = max(0, min(ball.x, width - 12))
  end
  if ball.y < 30 then dy = abs(dy)
  if touching(ball, bat) and dy > 0 then
    dy = -dy
    dx = (ball.x + 6 - bat.x - 40) / 7
    play "pop"
  end

  hit = touched(ball, brick)
  if hit is not nothing and hit <> brick then
    score += hit.points
    delete hit
    dy = -dy
    play "click"
    show
    if length(copies(brick)) = 0 then
      play "tada"
      build
      wait_for_serve
    end
  end

  if ball.y > height then
    lives -= 1
    play "boop"
    show
    wait_for_serve
    if lives = 0 then game_over
  end
end

to game_over
  if score > load("best", 0) then
    save "best", score
    message "{score}: that is the best yet!"
  else
    message "Game over. You scored {score}."
  end
  new_game
end
''')


def edwin():
    p = Project("Catch the Mouse", 520, 360, "#90dc70")
    p.words("score_words", 12, 8, 200, 24, "Mice: 0", 18, look="bold", colour="clear", ink="#1c4c1c")
    p.words("time_words", 380, 8, 130, 24, "30", 18, look="bold", colour="clear", ink="#1c4c1c")
    p.thing("picture", "mouse", 380, 200, 40, 40, "mouse")
    p.thing("picture", "cat", 60, 140, 64, 64, "edwin")
    p.words("hint", 20, 320, 480, 24, "Move Edwin with the arrow keys, or click where he should go", 12, look="centred", colour="clear", ink="#1c4c1c")
    p.image("edwin", CAT)
    p.image("mouse", MOUSE)
    return p.data('''
-- Edwin the cat, after a mouse. The pictures are in Pictures.
mice = 0
left = 30

to new_place
  mouse.x = random(20, width - 60)
  mouse.y = random(50, height - 70)
end

on start
  new_place
end

on tick
  if left = 0 then return
  if key_down("left") then move cat, -6, 0
  if key_down("right") then move cat, 6, 0
  if key_down("up") then move cat, 0, -6
  if key_down("down") then move cat, 0, 6
  cat.x = max(-10, min(cat.x, width - 54))
  cat.y = max(20, min(cat.y, height - 60))

  -- the mouse runs when he comes near
  if distance(cat, mouse) < 110 then
    away = angle(mouse.x - cat.x, mouse.y - cat.y) + random(-40, 40)
    move mouse, cos(away) * 4, sin(away) * 4
    if mouse.x < 0 or mouse.x > width - 40 or mouse.y < 40 or mouse.y > height - 40 then new_place
  end

  if distance(cat, mouse) < 34 then
    mice += 1
    score_words.text = "Mice: {mice}"
    play "chime"
    new_place
  end
end

on press
  if left > 0 then glide cat, mouse_x - 32, mouse_y - 32, distance_to_mouse() / 300
end

to distance_to_mouse
  return max(30, sqrt((mouse_x - cat.x - 32) ^ 2 + (mouse_y - cat.y - 32) ^ 2))
end

every 1 second
  if left = 0 then return
  left -= 1
  time_words.text = left
  if left = 0 then
    play "tada"
    again = choose("Edwin caught {mice} mice!", "Stop", "Again")
    if again <> "Again" then quit
    mice = 0
    left = 30
    score_words.text = "Mice: 0"
    new_place
  end
end
''')


def doodle():
    p = Project("Doodle", 520, 380, "#ffffff")
    p.thing("box", "tray", 0, 0, 520, 40, colour="#dcdce4")
    for i, c in enumerate(["#000000", "#d83030", "#f08020", "#f8d020", "#2c8030", "#3c80e8", "#8c58d8", "#ffffff"]):
        p.thing("oval", "pot%d" % (i + 1), 12 + i * 32, 8, 24, 24, colour=c)
    p.thing("slider", "fatness", 280, 8, 110, 24, colour="#5c5c68", value="6", lo="1", hi="40")
    p.button("wipe", 430, 8, 78, 24, "Wipe")
    p.image("icon", big(["................", "............00..", "...........0hh0.", "..........0hhh0.", ".........0hhh0..", "........0hhh0...", ".......0hhh0....",
                         "......0fff0.....", ".....0fff0......", "....0fff0.......", "...00ff0........", "..0000..........", ".000........9...", "...........99...",
                         ".9999999999.....", "................"]))
    return p.data('''
-- Draw with the mouse. Every pot has the same thing to do, so it is
-- written once: a click that no other handler takes.
colour = black

on press
  if me is not nothing then return
  px = mouse_x
  py = mouse_y
  mark
end

on drag
  mark
end

to mark
  if px is nothing then return
  draw_line px, py, mouse_x, mouse_y, colour, fatness.value
  px = mouse_x
  py = mouse_y
end

on release
  px = nothing
end

on click
  if me is nothing or me = tray then return
  colour = me.colour
  play "click"
end

on click wipe
  clear
  play "splash"
end
''')


def weather():
    p = Project("Weather", 400, 260, "#a8d4f8")
    p.thing("field", "town", 20, 20, 250, 28, "Dunfermline", size=14)
    p.button("look", 282, 20, 98, 28, "Look", "#5c9cf0")
    p.words("temperature", 20, 74, 360, 70, "", 48, look="bold", colour="clear", ink="#102860")
    p.words("rest", 20, 156, 360, 84, "Type a town, then press Look.", 14, colour="clear", ink="#102860")
    p.image("icon", big(["................", ".....j..........", "..j..j..j.......", "...j...j........", ".....jjj........", "jj..jjjjj.......", "....jjj666......",
                         "..j..j66666.....", ".j..66666666....", "...6666666666...", "..666666666666..", "..666666666666..", "...6666666666...", "................",
                         "................", "................"]))
    return p.data('''
-- The weather anywhere, from the free service at open-meteo.com.
-- This needs the network.

to get_weather
  rest.text = "Looking..."
  temperature.text = ""
  place = replace(trim(town.text), " ", "%20")
  found = from_json(fetch("https://geocoding-api.open-meteo.com/v1/search?count=1&name={place}"))
  if found is nothing then
    rest.text = "No answer. {fetch_error()}"
    return
  end
  if not has(found, "results") then
    rest.text = "I can't find {town.text}."
    return
  end
  where = found.results[1]
  data = from_json(fetch("https://api.open-meteo.com/v1/forecast?latitude={where.latitude}&longitude={where.longitude}&current=temperature_2m,wind_speed_10m,relative_humidity_2m"))
  if data is nothing then
    rest.text = "No answer. {fetch_error()}"
    return
  end
  temperature.text = "{data.current.temperature_2m} C"
  rest.text = "{where.name}, {where.country}{newline}Wind {data.current.wind_speed_10m} km/h{newline}Humidity {data.current.relative_humidity_2m}%"
end

on click look
  get_weather
end

on enter town
  get_weather
end
''')


def quiz():
    p = Project("Little Quiz", 440, 280, "#e4d4fc", pages=3)
    p.words("w1", 40, 60, 360, 40, "A Little Quiz", 36, look="serif centred", colour="clear", ink="#30145c", page=1)
    p.button("begin", 160, 150, 120, 36, "Begin", "#8c58d8", size=14, ink="#ffffff", page=1)
    p.words("question", 30, 26, 380, 60, "", 18, look="bold", colour="clear", ink="#30145c", page=2)
    for i in range(3):
        p.button("choice%d" % (i + 1), 60, 104 + i * 46, 320, 36, "", size=14, page=2)
    p.words("result", 40, 60, 360, 70, "", 24, look="serif centred", colour="clear", ink="#30145c", page=3)
    p.button("again", 160, 170, 120, 36, "Again", "#8c58d8", size=14, ink="#ffffff", page=3)
    p.image("icon", big(["................", "....ssssssss....", "...ss666666ss...", "..ss66ssss66ss..", "..ss66ssss66ss..", "..ssssssss66ss..", "..sssssss66sss..",
                         "..ssssss66ssss..", "..ssssss66ssss..", "..ssssssssssss..", "..ssssss66ssss..", "...sssss66sss...", "....ssssssss....", "................",
                         "................", "................"]))
    return p.data('''
-- Three pages: a start, the questions, the end. To make it your own,
-- change the questions: the first answer is always the right one.
questions = [
  [ask: "Which planet is nearest the sun?", answers: ["Mercury", "Venus", "Mars"]],
  [ask: "How many legs has a spider?", answers: ["Eight", "Six", "Ten"]],
  [ask: "What do bees make?", answers: ["Honey", "Jam", "Butter"]],
  [ask: "What is the capital of Scotland?", answers: ["Edinburgh", "Glasgow", "Dunfermline"]]
]
buttons = [choice1, choice2, choice3]

to start_again
  todo = shuffle(questions)
  n = 0
  right = 0
  page = 2
  next_one
end

to next_one
  n += 1
  if n > length(todo) then
    result.text = "You got {right} out of {length(todo)}."
    page = 3
    if right = length(todo) then play "tada" else play "chime"
    return
  end
  question.text = todo[n].ask
  mixed = shuffle(todo[n].answers)
  for i = 1 to 3
    b = buttons[i]
    b.text = mixed[i]
  end
end

to answer with
  if with = todo[n].answers[1] then
    right += 1
    play "ding"
  else
    play "buzz"
    message "It is {todo[n].answers[1]}."
  end
  next_one
end

on click begin
  start_again
end
on click again
  start_again
end
on click choice1
  answer me.text
end
on click choice2
  answer me.text
end
on click choice3
  answer me.text
end
''')


def piano():
    p = Project("Piano", 420, 220, "#4c3020")
    notes = ["C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5"]
    for i, n in enumerate(notes):
        p.thing("box", "key_" + n.lower(), 20 + i * 48, 60, 46, 140, "\n\n\n\n\n" + n, colour="#ffffff", ink="#8c8c98", size=14)
    for i, n in ((0, "C#4"), (1, "D#4"), (3, "F#4"), (4, "G#4"), (5, "A#4")):
        p.thing("box", "sharp_" + n[0].lower(), 52 + i * 48, 60, 30, 84, colour="#000000")
    p.button("tune", 20, 18, 110, 28, "Play a Tune", "#f8d020")
    p.words("hint", 150, 23, 250, 20, "Or press the keys a s d f g h j k", 12, colour="clear", ink="#fcd8a8")
    p.image("icon", big(["................", "0000000000000000", "0666066606660660", "0600060006660600", "0600060006660600", "0600060006660600", "0600060006660600",
                         "0600060006660600", "0666066606660660", "0666066606660660", "0666066606660660", "0666066606660660", "0000000000000000", "................",
                         "................", "................"]))
    return p.data('''
white = [key_c4, key_d4, key_e4, key_f4, key_g4, key_a4, key_b4, key_c5]
notes = ["C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5"]
keys = "asdfghjk"

to strike i
  k = white[i]
  k.colour = "#f8d020"
  note notes[i], 0.3
  wait 0.12
  k.colour = "white"
end

on press
  if me is nothing then return
  i = find(me, white)
  if i > 0 then
    strike i
  else if starts_with(me.name, "sharp") then
    note upper(part(me.name, 7)) & "#4", 0.3
  end
end

on key
  i = find(key, keys)
  if i > 0 then strike i
end

on click tune
  for each n in split("1 1 5 5 6 6 5 4 4 3 3 2 2 1")
    strike number(n)
    wait 0.2
  end
end
''')


def projects():
    return {"Hello": hello(), "Split the Bill": tip(), "Shopping List": shopping(), "Stopwatch": stopwatch(), "Little Quiz": quiz(), "Doodle": doodle(),
            "Piano": piano(), "Catch the Mouse": edwin(), "Bat and Ball": bricks(), "Weather": weather()}


if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    for name, data in projects().items():
        open(os.path.join(sys.argv[1], name + ".tinker"), "wb").write(data)
