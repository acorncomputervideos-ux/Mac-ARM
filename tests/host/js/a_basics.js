const p = (...a) => console.log(a.map(String).join(" "));
p(1 + 2, "a" + 1, 1 + "a", "3" * "4", 7 % 3, -7 % 3, 2 ** 10, 2 ** -1, 1 / 0, -1 / 0, 0 / 0, 5 / 2 | 0);
p(1 < 2, "a" < "b", "10" < "9", 10 < 9, null == undefined, null == 0, null >= 0, "" == 0, "1" == 1, NaN == NaN, [] == "", [1] == 1);
p(1 << 31, 1 << 32, -1 >>> 0, -1 >> 1, ~5, 5 & 3, 5 | 3, 5 ^ 3, 2147483648 | 0, 4294967297 | 0);
p(typeof 1, typeof "a", typeof undefined, typeof null, typeof {}, typeof p, typeof Symbol(), typeof nowhere, typeof class {});
p(0.1 + 0.2, 1e21, 1e-7, 123456789012345680000, 1.5e300, 100, 1e20, 0.000001, -0, [-0], 5e-324);
var x = 1; { let x = 2; p(x); } p(x);
p(h(), typeof late); function h() { return "hoisted"; } var late = 1;
try { early; let early = 1; } catch (e) { p(e.name); }
let i = 0; i++; ++i; p(i++, ++i, i--, --i, i);
let a = 5; a += 2; a *= 3; a -= 1; a /= 4; a %= 3; a **= 2; a <<= 3; a |= 1; a &= 0xff; a ^= 2; a >>= 1; a >>>= 0; p(a);
let n = null; n ??= 4; n ||= 5; n &&= 6; p(n, null ?? "d", 0 ?? "d", 0 || "d", 1 && "d");
const o = { a: 1, "b c": 2, 3: 4, ["d" + 1]: 5, get g() { return this.a; }, set g(v) { this.a = v; }, m() { return this.a * 2; }, a2: { b: { c: 7 } } };
p(o.a, o["b c"], o[3], o.d1, o.g, o.m(), o?.a2?.b.c, o?.zz?.b.c.d, o.zz?.(), o.m?.()); o.g = 10; p(o.a);
p(Object.keys(o).join(), "a" in o, "z" in o, delete o.a, "a" in o);
const { b: { c = 9 } = {}, q = 3, ...rest } = { z: 1, y: 2 }; p(c, q, JSON.stringify(rest));
const [f1, , f3 = 8, ...fr] = [1, 2, undefined, 4, 5]; p(f1, f3, fr);
let s1 = 1, s2 = 2; [s1, s2] = [s2, s1]; p(s1, s2); ({ s1, k: s2 = 12 } = { s1: 9 }); p(s1, s2);
function args(a, b = a + 1, ...c) { return [a, b, c.length, arguments.length].join(); } p(args(1), args(1, 2, 3, 4), args(1, undefined), args.length, args.name);
p(((a, b) => a + b)(1, 2), (() => ({ a: 1 }))().a, (a => a * 2)(4));
function outer() { let n = 0; return { up: () => ++n, get: () => n }; } const c1 = outer(), c2 = outer(); c1.up(); c1.up(); c2.up(); p(c1.get(), c2.get());
const fns = []; for (let i = 0; i < 3; i++) fns.push(() => i); p(fns.map(f => f())); var vf = []; for (var j = 0; j < 3; j++) vf.push(() => j); p(vf.map(f => f()));
for (const k in { a: 1, b: 2 }) p(k); for (const v of "h\u{1F600}y") p(v.length); for (const [k, v] of Object.entries({ q: 1 })) p(k, v);
outer: for (let i = 0; i < 3; i++) { for (let j = 0; j < 3; j++) { if (j == 1) continue outer; if (i == 2) break outer; p(i, j); } }
let w = 0; while (true) { if (w++ > 3) break; if (w == 2) continue; } p(w); do { w--; } while (w > 0); p(w);
function sw(x) { switch (x) { case 1: return "one"; case "1": return "str"; case 2: case 3: x = "two-three"; break; default: x = "def"; case 9: x += "9"; } return x; } p(sw(1), sw("1"), sw(2), sw(3), sw(7), sw(9));
function tf() { try { return "t"; } finally { p("fin"); } } p(tf()); function tf2() { for (;;) { try { break; } finally { p("fb"); } } try { throw 1; } catch { return "c"; } finally { return "f"; } } p(tf2());
function tf3() { try { try { throw new Error("in"); } finally { p("one"); } } catch (e) { return e.message; } } p(tf3());
function tf4() { for (const v of [1, 2, 3]) { try { if (v == 2) return v; } finally { p("v" + v); } } } p(tf4());
try { null.x; } catch (e) { p(e instanceof TypeError); } try { undefined.foo(); } catch (e) { p(e.name); } try { nope(); } catch (e) { p(e.name); } try { ({}).a(); } catch (e) { p(e.name); }
try { const k = 1; k = 2; } catch (e) { p(e.name); } try { x(); } catch (e) { p(e.name); } try { new (() => 1)(); } catch (e) { p(e.name); } try { (function f() { f(); })(); } catch (e) { p(e.name); }
p(`a${1 + 1}b${`n${3}`}c`, `line
two`); const tag = (s, ...v) => s.raw.join("|") + v.join(); p(tag`a\n${1}b${2}c`);
p("\x41\u0042\u{43}\101\n".length, 'it\'s', "\
joined"); p(0x1f, 0b101, 0o17, 1_000_000, .5, 5., 1e3, 0xffffffff);
p(void 0, (1, 2), !0, !!"", +"12", -"3", +"", +" 12 ", +"1x", +[], +{}, +null, +undefined, +true, +"0x1f", +"Infinity");
if (1) p("if"); else p("else"); if (0) ; else p("else2"); p(1 ? 2 ? "a" : "b" : "c");
var self = this; p(this === globalThis, (function () { return this === globalThis; })(), (function () { "use strict"; return this; })());
p([1, , 3].length, 1 in [1, , 3], [, 1].length, [1, 2, 3,].length); p([..."abc", ...[1, 2]], Math.max(...[1, 5, 3], 4)); p({ ...{ a: 1 }, b: 2, ...null, ...{ a: 3 } }.a);
label: { p("in"); break label; p("no"); } eval("var ev = 5"); p(ev, eval("1+1")); p(new Function("a", "b", "return a*b")(3, 4));
var getter = { get a() { return 1; } }; getter.a = 5; p(getter.a); let asi = 1
let asi2 = asi
++asi
p(asi, asi2); const re = /[/]\/(a)/g, di = 4 / 2 / 1; p(re, di, re.source); p(a = 3, a); if (a) { function inner() { return 1; } } p(typeof inner);
p(((a, { b, c: [d] }) => a + b + d)(1, { b: 2, c: [3] })); p((function () { return typeof arguments; })()); p([10, 1, 3].sort(), [3, 1, 2].sort((a, b) => b - a));
var arr = [1, 2, 3]; arr.length = 1; p(arr); arr[3] = 4; p(arr.length, arr); arr.foo = 1; p(Object.keys(arr)); p("b" + -0, 1 / -0, Object.is(-0, 0));
p(1.0.toFixed(2), 255..toString(16), (25).toString(2), (0.5).toString(2), (-255).toString(36), 1e21 + 1, 123.456.toFixed(1), 0.000001234.toString(), (1234.5678).toExponential(2), (0.1).toPrecision(21), 1.005.toFixed(2), 1e-10.toFixed(2), (1.45).toFixed(1), 10.235.toFixed(2));
do p("once"); while (0) p("after"); var { length } = "hello"; p(length); p(((a, b) => { a++; return a + b; })(1, 2)); p(!function () { }()); p(-(2 ** 2), (-2) ** 2, 2 ** 3 ** 2); p("a,b".split(","), "x" in { x: 1 } ? 1 : 2);
for (var z = 0, zz = 10; z < zz; z += 3, zz--); p(z, zz); for (const q of [1, 2, 3].entries()) p(q); p([1, 2, 3].at(-1), "abc".at(-1)); p(new Date(0).toISOString()); p([[1, 2], [3]].toString(), String(null), String([null, undefined, 1]), [] + {}, [] + []);
p(isNaN("a"), parseInt("12px"), parseInt("0x1F"), parseInt("z", 36), parseFloat("3.14abc"), parseFloat(".5"), parseFloat("-1e3x"), Number("12px"), Number(""), parseInt(""), parseInt("-0"), parseFloat("1e"), parseFloat("1.e2"));
