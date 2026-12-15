/* Scribble's resource (original): the driver, its code as Retro68 linked it.
 * A desk accessory's name begins with a NUL character in System 7's
 * files; Ninefold also takes a name without one, as here. */
data 'DRVR' (12, "Scribble", purgeable) {
    $$read("Scribble.flt")
};
