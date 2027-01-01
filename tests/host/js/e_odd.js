// the old corners: with, RegExp.$1, functions in blocks, proxies passing things on
var o = { a: 1, f() { return this === o }, g: "o" }, a = "page", z = "z";
with (o) { console.log(a, z, typeof a, typeof nothing, f()); a = 5; z = "zz"; }
console.log(o.a, a, z);
(function () {
    var q = 1;
    with ({ q: 2, r: 3 }) { var inner = function () { return q + r }; with ({ r: 10 }) { q++; console.log(q, r, inner()) } console.log(inner()) }
    console.log(q);
})();
console.log(new Function("obj", "var p='';with(obj){p+=n;(function(){p+=m})()}return p")({ n: 1, m: 2 }));
/(\d+)-(\w+)/.test("ab 12-cd!"); console.log(RegExp.$1, RegExp.$2, RegExp.$3 === "", RegExp.lastMatch);
console.log(typeof hoisted); { function hoisted() { return 1 } } console.log(typeof hoisted);
(function () { "use strict"; { function in_() {} } console.log(typeof in_) })();
var seen = [], t = { n: 1, l: [1] }, p = new Proxy(t, { set(t, k, v, r) { seen.push(k); return Reflect.set(t, k, v, r) } });
p.n++; p.m = 3; console.log(JSON.stringify(t), seen.join());
var pl = new Proxy(t.l, { set(t, k, v, r) { return Reflect.set(t, k, v, r) } }); pl.push(7); pl[4] = 1; console.log(t.l.length, t.l[1]);
