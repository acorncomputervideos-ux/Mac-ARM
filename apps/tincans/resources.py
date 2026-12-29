"""Tin Cans' resources (original); tools/mkapp.py runs it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import appres  # noqa: E402
import icons  # noqa: E402
from sounds import _env, _noise  # noqa: E402

TYPE, CREATOR = b"APPL", b"NfTc"
NAME = "Tin Cans"


def tin(t, f, long):                            # a tin struck: partials that don't quite agree
    return _env(t, 0.002, long) * (0.4 * math.sin(2 * math.pi * f * t) + 0.24 * math.sin(2 * math.pi * f * 2.76 * t) * math.exp(-t * 14) +
                                   0.14 * math.sin(2 * math.pi * f * 5.4 * t) * math.exp(-t * 30))


def send(t):                                    # up the string
    f = 340 + 900 * min(t / 0.13, 1) ** 2
    return 0.34 * _env(t, 0.01, 0.07) * math.sin(2 * math.pi * f * t) + 0.05 * _noise() * _env(t, 0.02, 0.05)


def got(t):                                     # tink, tonk
    return tin(t, 880, 0.12) + (tin(t - 0.11, 1175, 0.2) if t > 0.11 else 0)


def twang(t):                                   # a string pulled and let go
    f = 118 * (1 + 0.05 * math.exp(-t * 9) + 0.012 * math.sin(2 * math.pi * 7 * t))
    return _env(t, 0.002, 0.4) * sum(math.sin(2 * math.pi * f * k * t) * math.exp(-t * k * 1.3) / k for k in range(1, 9)) * 0.42


def on(t):
    return sum(tin(t - k * 0.09, f, 0.22) for k, f in enumerate((587, 740, 880, 1175)) if t > k * 0.09) * 0.8


def resources(rf, r):
    appres.standard(rf, r, NAME, CREATOR, "1.1",
                    "A messenger whose friends are played by an AI service you choose, or read from a script.",
                    [("File", ["Settings…/;", "-", "Save Conversation…/S", "Clear This Conversation/K", "-", "Quit/Q"]),
                     ("Edit", ["(Undo/Z", "-", "Cut/X", "Copy/C", "Paste/V", "-", "Copy the Last Message", "Copy the Whole Conversation"]),
                     ("Friends", ["Twang the String/T", "Read Aloud", "-", "New Friend…/N", "Change This Friend…", "Forget This Friend"])],
                    icons.tincans_app(), (760, 520), 11264,
                    snds=[(201, send, 0.22), (202, got, 0.5), (203, twang, 1.1), (204, on, 0.9)])
