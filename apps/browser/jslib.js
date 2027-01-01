// Web Browser's JavaScript: the part of the library written in itself.
// tools/jsprelude.py squeezes it into jsprelude.h.
(function () {
  "use strict";
  const hide = (o, m) => {
    for (const k of Reflect.ownKeys(m)) {
      const d = Object.getOwnPropertyDescriptor(m, k);
      d.enumerable = false;
      Object.defineProperty(o, k, d);
    }
  };
  hide(Array.prototype, {
    findLast(f, t) { for (let i = this.length - 1; i >= 0; i--) if (f.call(t, this[i], i, this)) return this[i]; },
    findLastIndex(f, t) { for (let i = this.length - 1; i >= 0; i--) if (f.call(t, this[i], i, this)) return i; return -1; },
    flatMap(f, t) { return this.map(f, t).flat(); },
    copyWithin(to, a, b) {
      const n = this.length, at = (v, d) => v === undefined ? d : (v = Math.trunc(v) || 0) < 0 ? Math.max(n + v, 0) : Math.min(v, n);
      const s = Array.prototype.slice.call(this, at(a, 0), at(b, n));
      to = at(to, 0);
      for (let i = 0; i < s.length && to + i < n; i++) this[to + i] = s[i];
      return this;
    },
    toReversed() { return Array.from(this).reverse(); },
    toSorted(f) { return Array.from(this).sort(f); },
    toSpliced(...a) { const r = Array.from(this); r.splice(...a); return r; },
    with(i, v) { const r = Array.from(this); i = i < 0 ? i + r.length : i; if (i < 0 || i >= r.length) throw new RangeError("not in the list"); r[i] = v; return r; },
    toLocaleString(...a) { return this.map(v => v == null ? "" : v.toLocaleString(...a)).join(","); }
  });
  const group = (l, f, get, put) => { let i = 0; for (const v of l) { const k = f(v, i++); const g = get(k); if (g) g.push(v); else put(k, [v]); } };
  hide(Object, {
    getOwnPropertyDescriptors(o) { const r = {}; for (const k of Reflect.ownKeys(o)) r[k] = Object.getOwnPropertyDescriptor(o, k); return r; },
    groupBy(l, f) { const r = Object.create(null); group(l, f, k => r[k], (k, v) => { r[k] = v; }); return r; }
  });
  hide(Map, { groupBy(l, f) { const r = new Map(); group(l, f, k => r.get(k), (k, v) => r.set(k, v)); return r; } });
  hide(Object.prototype, {
    __defineGetter__(k, f) { Object.defineProperty(this, k, { get: f, enumerable: true, configurable: true }); },
    __defineSetter__(k, f) { Object.defineProperty(this, k, { set: f, enumerable: true, configurable: true }); }
  });
  hide(Set.prototype, {
    union(o) { const r = new Set(this); for (const v of o.keys()) r.add(v); return r; },
    intersection(o) { const r = new Set(); for (const v of this) if (o.has(v)) r.add(v); return r; },
    difference(o) { const r = new Set(); for (const v of this) if (!o.has(v)) r.add(v); return r; },
    symmetricDifference(o) { const r = new Set(this); for (const v of o.keys()) if (this.has(v)) r.delete(v); else r.add(v); return r; },
    isSubsetOf(o) { for (const v of this) if (!o.has(v)) return false; return true; },
    isSupersetOf(o) { for (const v of o.keys()) if (!this.has(v)) return false; return true; },
    isDisjointFrom(o) { for (const v of this) if (o.has(v)) return false; return true; }
  });
  hide(String, { raw(s, ...v) { let r = ""; for (let i = 0; i < s.raw.length; i++) r += s.raw[i] + (i + 1 < s.raw.length && i < v.length ? v[i] : ""); return r; } });
  const kept = new Map();
  hide(Symbol, {
    for(k) { k = String(k); if (!kept.has(k)) kept.set(k, Symbol(k)); return kept.get(k); },
    keyFor(s) { for (const [k, v] of kept) if (v === s) return k; }
  });
  hide(Promise.prototype, {
    catch(f) { return this.then(undefined, f); },
    finally(f) { return typeof f !== "function" ? this.then(f, f) : this.then(v => Promise.resolve(f()).then(() => v), e => Promise.resolve(f()).then(() => { throw e; })); }
  });
  const many = (l, each, end) => new Promise((yes, no) => {
    const r = [];
    let left = 1, i = 0;
    const done = () => { if (!--left) end(r, yes, no); };
    for (const p of l) { const n = i++; left++; each(Promise.resolve(p), v => { r[n] = v; done(); }, yes, no); }
    done();
  });
  hide(Promise, {
    all(l) { return many(l, (p, put, yes, no) => p.then(put, no), (r, yes) => yes(r)); },
    allSettled(l) { return many(l, (p, put) => p.then(value => put({ status: "fulfilled", value }), reason => put({ status: "rejected", reason })), (r, yes) => yes(r)); },
    any(l) { return many(l, (p, put, yes) => p.then(yes, put), (r, yes, no) => no(new AggregateError(r, "every promise was turned down"))); },
    race(l) { return new Promise((yes, no) => { for (const p of l) Promise.resolve(p).then(yes, no); }); },
    withResolvers() { let resolve, reject; const promise = new Promise((a, b) => { resolve = a; reject = b; }); return { promise, resolve, reject }; }
  });
  const typed = Object.getPrototypeOf(Uint8Array.prototype);
  hide(typed, {
    map(f, t) { const r = new this.constructor(this.length); for (let i = 0; i < r.length; i++) r[i] = f.call(t, this[i], i, this); return r; },
    filter(f, t) { return new this.constructor(Array.from(this).filter(f, t)); },
    slice(a, b) { return new this.constructor(Array.prototype.slice.call(this, a, b)); },
    sort(f) { const r = Array.from(this).sort(f || ((a, b) => a - b)); this.set(r); return this; },
    toString() { return this.join(); }
  });
  for (const T of [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array, Float32Array, Float64Array])
    hide(T, { from(l, f) { return new T(Array.from(l, f)); }, of(...a) { return new T(a); } });
  const view = {};
  for (const [n, T] of [["Int8", Int8Array], ["Uint8", Uint8Array], ["Int16", Int16Array], ["Uint16", Uint16Array], ["Int32", Int32Array], ["Uint32", Uint32Array], ["Float32", Float32Array], ["Float64", Float64Array]]) {
    const one = new T(1), bytes = new Uint8Array(one.buffer), s = bytes.length;
    view["get" + n] = function (at, little) {
      if (!(at >= 0) || at + s > this.byteLength) throw new RangeError("outside the view");
      for (let i = 0; i < s; i++) bytes[little ? i : s - 1 - i] = this.bytes_[at + i];
      return one[0];
    };
    view["set" + n] = function (at, v, little) {
      if (!(at >= 0) || at + s > this.byteLength) throw new RangeError("outside the view");
      one[0] = v;
      for (let i = 0; i < s; i++) this.bytes_[at + i] = bytes[little ? i : s - 1 - i];
    };
  }
  class DataView {
    constructor(buffer, at = 0, n = buffer.byteLength - at) {
      hide(this, { buffer, byteOffset: at, byteLength: n, bytes_: new Uint8Array(buffer, at, n) });
    }
  }
  hide(DataView.prototype, view);
  hide(ArrayBuffer, { isView(v) { return typed.isPrototypeOf(v) || v instanceof DataView; } });
  class WeakRef { #v; constructor(v) { this.#v = v; } deref() { return this.#v; } }
  class FinalizationRegistry { register() {} unregister() {} }

  // Words for people: numbers and dates as they are written in Britain (or America, if asked)
  const MON = "January February March April May June July August September October November December".split(" ");
  const DAY = "Sunday Monday Tuesday Wednesday Thursday Friday Saturday".split(" ");
  const money = { GBP: "£", USD: "$", EUR: "€", JPY: "¥" };
  const num = (x, o = {}) => {
    if (x !== x) return "NaN";
    const pc = o.style === "percent", cash = o.style === "currency";
    if (pc) x *= 100;
    if (Math.abs(x) === Infinity) return x < 0 ? "-∞" : "∞";
    let lo = o.minimumFractionDigits ?? (cash ? 2 : 0), hi = o.maximumFractionDigits ?? Math.max(lo, cash ? 2 : pc ? 0 : 3), tail = "";
    if (o.notation === "compact") {
      const a = Math.abs(x), k = a >= 1e9 ? [1e9, "bn"] : a >= 1e6 ? [1e6, "m"] : a >= 1e3 ? [1e3, "K"] : [1, ""];
      x /= k[0]; tail = k[1]; hi = Math.abs(x) < 100 && k[0] > 1 ? 1 : 0; lo = 0;
    }
    let [a, b = ""] = Math.abs(x).toFixed(Math.min(hi, 20)).split(".");
    while (b.length > lo && b.endsWith("0")) b = b.slice(0, -1);
    if (o.useGrouping !== false) a = a.replace(/\B(?=(\d{3})+$)/g, ",");
    a = a.padStart(o.minimumIntegerDigits || 1, "0");
    return (x < 0 ? "-" : "") + (cash ? money[o.currency] || o.currency + " " : "") + a + (b ? "." + b : "") + tail + (pc ? "%" : "");
  };
  const two = n => String(n).padStart(2, "0");
  const some = (l, by) => l.filter(x => x || x === 0).join(by);
  const styles = { full: { weekday: "long", day: "numeric", month: "long", year: "numeric" }, long: { day: "numeric", month: "long", year: "numeric" }, medium: { day: "numeric", month: "short", year: "numeric" }, short: { day: "2-digit", month: "2-digit", year: "numeric" } };
  const date = (d, where, o, need) => {
    if (isNaN(d)) return "Invalid Date";
    o = { ...o };
    const us = String(where ?? "").startsWith("en-US"), utc = o.timeZone === "UTC" ? "UTC" : "", g = k => d["get" + utc + k]();
    if (o.dateStyle) Object.assign(o, styles[o.dateStyle]);
    if (o.timeStyle) { o.hour = o.minute = "2-digit"; if (o.timeStyle !== "short") o.second = "2-digit"; }
    if (!(o.weekday || o.year || o.month || o.day || o.hour || o.minute || o.second)) {
      if (need !== "time") { o.day = o.month = us ? "numeric" : "2-digit"; o.year = "numeric"; }
      if (need !== "date") { o.hour = us ? "numeric" : "2-digit"; o.minute = o.second = "2-digit"; }
    }
    const day = o.day && (o.day === "2-digit" ? two(g("Date")) : g("Date")), year = o.year && (o.year === "2-digit" ? two(g("FullYear") % 100) : g("FullYear")), m = g("Month");
    const words = o.month === "long" || o.month === "short", month = o.month && (words ? o.month === "long" ? MON[m] : MON[m].slice(0, 3) : o.month === "2-digit" ? two(m + 1) : m + 1);
    const wd = o.weekday && (o.weekday === "long" ? DAY[g("Day")] : DAY[g("Day")].slice(0, 3));
    let ds = words ? us ? some([some([month, day], " "), year], ", ") : some([day, month, year], " ") : some(us ? [month, day, year] : [day, month, year], "/");
    ds = wd ? ds ? wd + (us || !words ? ", " : " ") + ds : wd : ds;
    let ts = "";
    if (o.hour || o.minute || o.second) {
      const h12 = o.hour12 ?? (us && o.hourCycle !== "h23"), h = g("Hours"), H = h12 ? h % 12 || 12 : h;
      ts = some([o.hour && (o.hour === "2-digit" || !h12 ? two(H) : H), o.minute && two(g("Minutes")), o.second && two(g("Seconds"))], ":");
      if (h12 && o.hour) ts += us ? h < 12 ? " AM" : " PM" : h < 12 ? " am" : " pm";
    }
    return some([ds, ts], ", ");
  };
  hide(Number.prototype, { toLocaleString(w, o) { return num(+this, o); } });
  hide(Date.prototype, {
    toLocaleString(w, o) { return date(this, w, o); },
    toLocaleDateString(w, o) { return date(this, w, o, "date"); },
    toLocaleTimeString(w, o) { return date(this, w, o, "time"); },
    getYear() { return this.getFullYear() - 1900; }
  });
  const kind = (f, more) => {
    const C = class {
      constructor(w, o) { hide(this, { where: w, o: o || {}, format: x => f(x, w, o || {}) }); }
      resolvedOptions() { return { locale: "en-GB", timeZone: "Europe/London", ...this.o }; }
      formatToParts(x) { return [{ type: "literal", value: this.format(x) }]; }
      static supportedLocalesOf(l) { return [].concat(l || []); }
    };
    hide(C.prototype, more || {});
    return C;
  };
  const Intl = {
    NumberFormat: kind((x, w, o) => num(+x, o)),
    DateTimeFormat: kind((x, w, o) => date(x === undefined ? new Date() : new Date(x), w, o, "date")),
    Collator: kind(() => "", { compare(a, b) { return String(a).localeCompare(b); } }),
    PluralRules: kind(() => "", {
      select(n) {
        if (this.o.type !== "ordinal") return n === 1 ? "one" : "other";
        const t = n % 100 > 10 && n % 100 < 14 ? 0 : n % 10;
        return t === 1 ? "one" : t === 2 ? "two" : t === 3 ? "few" : "other";
      }
    }),
    ListFormat: kind((l, w, o) => { l = [...l]; return l.length < 2 ? l.join() : l.slice(0, -1).join(", ") + (o.type === "disjunction" ? " or " : " and ") + l[l.length - 1]; }),
    RelativeTimeFormat: kind(() => "", {
      format(n, u) {
        u = u.replace(/s$/, "");
        const a = Math.abs(n), t = a + " " + u + (a === 1 ? "" : "s");
        return this.o.numeric === "auto" && u === "day" && a < 2 ? ["yesterday", "today", "tomorrow"][n + 1] : n < 0 || Object.is(n, -0) ? t + " ago" : "in " + t;
      }
    })
  };
  const clone = (v, seen) => {
    if (typeof v === "function" || typeof v === "symbol") throw new TypeError("that can't be cloned");
    if (typeof v !== "object" || v === null) return v;
    if (seen.has(v)) return seen.get(v);
    const keep = r => { seen.set(v, r); return r; };
    if (v instanceof Date) return keep(new Date(+v));
    if (v instanceof RegExp) return keep(new RegExp(v.source, v.flags));
    if (v instanceof Map) { const r = keep(new Map()); for (const [k, x] of v) r.set(clone(k, seen), clone(x, seen)); return r; }
    if (v instanceof Set) { const r = keep(new Set()); for (const x of v) r.add(clone(x, seen)); return r; }
    if (v instanceof ArrayBuffer || typed.isPrototypeOf(v)) return keep(v.slice());
    if (v instanceof Error) return keep(new v.constructor(v.message));
    const r = keep(Array.isArray(v) ? [] : {});
    for (const k of Object.keys(v)) r[k] = clone(v[k], seen);
    return r;
  };
  const times = new Map(), counts = new Map();
  hide(console, {
    assert(ok, ...a) { if (!ok) console.error("Assertion failed:", ...a); },
    count(n = "default") { counts.set(n, (counts.get(n) || 0) + 1); console.log(n + ": " + counts.get(n)); },
    time(n = "default") { times.set(n, Date.now()); },
    timeEnd(n = "default") { console.log(n + ": " + (Date.now() - times.get(n)) + " ms"); },
    timeLog(n = "default") { console.log(n + ": " + (Date.now() - times.get(n)) + " ms"); },
    table(v) { console.log(v); }, group(...a) { console.log(...a); }, groupCollapsed(...a) { console.log(...a); }, groupEnd() {}, clear() {}
  });
  hide(globalThis, {
    DataView, WeakRef, FinalizationRegistry, Intl,
    BigInt(v) { const n = Math.trunc(Number(v)); if (n !== n) throw new SyntaxError("that isn't a whole number"); return n; },
    structuredClone(v) { return clone(v, new Map()); }
  });
})();
