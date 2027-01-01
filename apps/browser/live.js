// Navigator's live pages: what scripts find in a page, from the DOM and
// HTML Living Standards. Original code. `N` is what live.c gives; it goes
// from the global object before any script of the page's runs.
(function (G) {
  "use strict";
  const N = G.__n, H = N.hook, P = N.protos, node = N.node;
  delete G.__n;
  const own = Object.getOwnPropertyDescriptor, def = Object.defineProperty;
  const give = (o, m) => { for (const k of Reflect.ownKeys(m)) { const d = own(m, k); d.enumerable = false; d.configurable = true; def(o, k, d); } return o; };
  const take = (o, ...names) => { for (const k of names) { const d = own(node, k); d.configurable = true; def(o, k, d); } };
  const hid = (o, k, v) => def(o, k, { value: v, writable: true, configurable: true, enumerable: false });
  let saying = false;
  const say = e => {                      // what nobody caught
    let told = false;
    if (!saying) { saying = true; try { told = !send(G, new ErrorEvent("error", { message: "Uncaught " + String(e), error: e, cancelable: true }), true); } catch {} saying = false; }
    N.report(e, told);
  };
  H.threw = say;
  const safe = (f, self, ...a) => { try { return f.apply(self, a); } catch (e) { say(e); } };
  const klass = (...c) => { for (const k of c) { hid(G, k.name, k); hid(k.prototype, Symbol.toStringTag, k.name); } };
  const err = (name, words) => new DOMException(words, name);
  class DOMException extends Error {
    constructor(m = "", n = "Error") { super(m); hid(this, "name", n); }
    get code() { return { NotFoundError: 8, NotSupportedError: 9, InvalidStateError: 11, SyntaxError: 12, AbortError: 20, QuotaExceededError: 22, TimeoutError: 23 }[this.name] || 0; }
  }

  // ---- addresses ----
  const PORTS = { "http:": "80", "https:": "443", "ws:": "80", "wss:": "443", "ftp:": "21", "file:": "" };
  const pct = (s, re) => s.replace(re, c => { try { return encodeURIComponent(c).replace(/[!'()*]/g, x => "%" + x.charCodeAt(0).toString(16).toUpperCase()); } catch { return "%EF%BF%BD"; } });
  const readURL = (s, base) => {
    s = String(s).trim().replace(/[\t\n\r]/g, "");
    const r = { protocol: "", username: "", password: "", hostname: "", port: "", pathname: "", search: "", hash: "", flat: false };
    let i = s.indexOf("#");
    if (i >= 0) { r.hash = s.slice(i); s = s.slice(0, i); if (r.hash === "#") r.hash = ""; r.hash = pct(r.hash, /[\s"<>`]|[^\x00-\x7f]+/g); }
    let m = /^([a-zA-Z][a-zA-Z0-9+.-]*):/.exec(s);
    if (m && base && PORTS[m[0].toLowerCase()] !== undefined && m[0].toLowerCase() === base.protocol && !/^[\/\\]{2}/.test(s.slice(m[0].length))) { s = s.slice(m[0].length); m = null; }
    if (m) {
      r.protocol = m[0].toLowerCase();
      s = s.slice(m[0].length);
      if (PORTS[r.protocol] === undefined && !s.startsWith("//")) {
        r.flat = true;
        i = s.indexOf("?");
        if (i >= 0) { r.search = s.slice(i); s = s.slice(0, i); }
        r.pathname = s;
        return r;
      }
      if (PORTS[r.protocol] !== undefined) s = "//" + s.replace(/^[\/\\]+/, "");
    } else {
      if (!base) return null;
      r.protocol = base.protocol;
      if (base.flat) { if (s) return null; return Object.assign({}, base, { hash: r.hash }); }
    }
    i = s.indexOf("?");
    if (i >= 0) { r.search = s.slice(i); s = s.slice(0, i); if (r.search === "?") r.search = ""; }
    s = s.replace(/\\/g, "/");
    if (s.startsWith("//")) {
      i = s.indexOf("/", 2);
      let a = i < 0 ? s.slice(2) : s.slice(2, i);
      s = i < 0 ? "/" : s.slice(i);
      i = a.lastIndexOf("@");
      if (i >= 0) { const u = a.slice(0, i), c = u.indexOf(":"); r.username = c < 0 ? u : u.slice(0, c); r.password = c < 0 ? "" : u.slice(c + 1); a = a.slice(i + 1); }
      const p = /:(\d*)$/.exec(a);
      if (p) { a = a.slice(0, p.index); r.port = p[1] && p[1].replace(/^0+(?=\d)/, "") !== PORTS[r.protocol] ? p[1].replace(/^0+(?=\d)/, "") : ""; if (+r.port > 65535) return null; }
      if ((!a && r.protocol !== "file:") || /[\s#%\/<>?@\\^|]/.test(a) || (/:/.test(a) && a[0] !== "[")) return null;
      r.hostname = a.toLowerCase();
    } else {
      r.username = base.username; r.password = base.password; r.hostname = base.hostname; r.port = base.port;
      if (!s) { s = base.pathname; if (i < 0) r.search = base.search; }
      else if (s[0] !== "/") s = base.pathname.slice(0, base.pathname.lastIndexOf("/") + 1) + s;
    }
    const out = [];
    const parts = s.split("/");
    parts.shift();
    parts.forEach((p, k) => {
      const last = k === parts.length - 1, l = p.toLowerCase().replace(/%2e/g, ".");
      if (l === "..") { out.pop(); if (last) out.push(""); }
      else if (l === ".") { if (last) out.push(""); }
      else out.push(p);
    });
    r.pathname = "/" + pct(out.join("/"), /[\s"<>`{}^]|[^\x00-\x7f]+/g);
    r.search = pct(r.search, /[\s"<>']|[^\x00-\x7f]+/g);
    return r;
  };
  const hostOf = u => u.hostname + (u.port ? ":" + u.port : "");
  const writeURL = u => u.protocol + (u.flat ? "" : "//" + (u.username ? u.username + (u.password ? ":" + u.password : "") + "@" : "") + hostOf(u)) + u.pathname + u.search + u.hash;
  const form = s => encodeURIComponent(s).replace(/%20/g, "+").replace(/[!'()~]/g, c => "%" + c.charCodeAt(0).toString(16).toUpperCase());
  const unform = s => { s = s.replace(/\+/g, " "); try { return decodeURIComponent(s); } catch { return s.replace(/(%[0-9a-f]{2})+/gi, x => { try { return decodeURIComponent(x); } catch { return "\ufffd"; } }); } };
  const well = s => String(s).replace(/[\ud800-\udbff](?![\udc00-\udfff])|(^|[^\ud800-\udbff])[\udc00-\udfff]/g, "$1\ufffd");
  const pairs = C => give(C.prototype, {
    get size() { return this._l.length; },
    get(k) { k = String(k); const p = this._l.find(p => p[0] === k); return p ? p[1] : null; },
    getAll(k) { k = String(k); return this._l.filter(p => p[0] === k).map(p => p[1]); },
    has(k) { k = String(k); return this._l.some(p => p[0] === k); },
    forEach(f, t) { for (const p of this._l.slice()) f.call(t, p[1], p[0], this); },
    *entries() { for (const p of this._l) yield [p[0], p[1]]; },
    *keys() { for (const p of this._l) yield p[0]; },
    *values() { for (const p of this._l) yield p[1]; },
    [Symbol.iterator]() { return this.entries(); }
  });
  class URLSearchParams {
    constructor(q) {
      hid(this, "_l", []); hid(this, "_u", null);
      if (q == null) return;
      if (typeof q === "object" && typeof q[Symbol.iterator] === "function") for (const [k, v] of q) this._l.push([String(k), String(v)]);
      else if (typeof q === "object") for (const k of Object.keys(q)) this._l.push([k, String(q[k])]);
      else this._read(String(q));
    }
    _read(q) { this._l.length = 0; for (const p of q.replace(/^\?/, "").split("&")) if (p) { const i = p.indexOf("="); this._l.push(i < 0 ? [unform(p), ""] : [unform(p.slice(0, i)), unform(p.slice(i + 1))]); } }
    _new() { if (this._u) { const s = this.toString(); this._u.search = s ? "?" + s : ""; } }
    append(k, v) { this._l.push([String(k), String(v)]); this._new(); }
    delete(k) { k = String(k); this._l = this._l.filter(p => p[0] !== k); this._new(); }
    set(k, v) { k = String(k); const i = this._l.findIndex(p => p[0] === k); if (i < 0) this._l.push([k, String(v)]); else { this._l = this._l.filter((p, j) => j <= i || p[0] !== k); this._l[i] = [k, String(v)]; } this._new(); }
    sort() { this._l.sort((a, b) => a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0); this._new(); }
    toString() { return this._l.map(p => form(well(p[0])) + "=" + form(well(p[1]))).join("&"); }
  }
  pairs(URLSearchParams);
  class URL {
    constructor(s, base) {
      const b = base === undefined ? null : readURL(base, null), u = base !== undefined && !b ? null : readURL(s, b);
      if (!u) throw new TypeError("Invalid URL: " + s);
      hid(this, "_u", u);
    }
    get href() { return writeURL(this._u); }
    set href(s) { const u = readURL(s, null); if (!u) throw new TypeError("Invalid URL: " + s); this._u = u; if (this._p) this._p._read(u.search); }
    get origin() { return this._u.flat || this._u.protocol === "file:" ? "null" : this._u.protocol + "//" + hostOf(this._u); }
    get host() { return hostOf(this._u); }
    set host(h) { const m = /^(.*?)(?::(\d+))?$/.exec(h); this._u.hostname = m[1].toLowerCase(); this._u.port = m[2] && m[2] !== PORTS[this._u.protocol] ? m[2] : ""; }
    get hostname() { return this._u.hostname; }
    set hostname(h) { this._u.hostname = String(h).toLowerCase(); }
    get port() { return this._u.port; }
    set port(p) { p = String(p); this._u.port = p === PORTS[this._u.protocol] ? "" : p; }
    get protocol() { return this._u.protocol; }
    set protocol(p) { this._u.protocol = String(p).replace(/:?$/, ":").toLowerCase(); }
    get username() { return this._u.username; }
    set username(v) { this._u.username = encodeURIComponent(v); }
    get password() { return this._u.password; }
    set password(v) { this._u.password = encodeURIComponent(v); }
    get pathname() { return this._u.pathname; }
    set pathname(p) { const u = readURL(String(p).replace(/[?#]/g, encodeURIComponent).replace(/^\/?/, "/"), this._u); if (u) this._u.pathname = u.pathname; }
    get search() { return this._u.search; }
    set search(q) { q = String(q).replace(/^\?/, ""); this._u.search = q ? "?" + pct(q.replace(/#/g, "%23"), /[\s"<>']|[^\x00-\x7f]+/g) : ""; if (this._p) this._p._read(this._u.search); }
    get hash() { return this._u.hash; }
    set hash(h) { h = String(h).replace(/^#/, ""); this._u.hash = h ? "#" + pct(h, /[\s"<>`]|[^\x00-\x7f]+/g) : ""; }
    get searchParams() { if (!this._p) { hid(this, "_p", new URLSearchParams(this._u.search)); this._p._u = this._u; } return this._p; }
    toString() { return this.href; }
    toJSON() { return this.href; }
  }
  give(URL, {
    canParse(s, b) { try { new URL(s, b); return true; } catch { return false; } },
    parse(s, b) { try { return new URL(s, b); } catch { return null; } },
    createObjectURL() { return "blob:null/0"; }, revokeObjectURL() {}
  });
  let here = readURL(N.url, null) || readURL("about:blank", null), baseTag;
  const baseOf = () => { const b = D.querySelector("base[href]"), u = b && readURL(b.getAttribute("href"), here); return u || here; };
  const full = s => { const u = readURL(s, baseOf()); return u ? writeURL(u) : String(s); };

  // ---- events ----
  const LIS = Symbol("listeners"), ON = Symbol("on"), FIRED = Symbol("fired");
  const t0 = Date.now(), now = () => Date.now() - t0;
  class Event {
    constructor(type, o = {}) {
      if (!arguments.length) throw new TypeError("an event needs a type");
      o = o || {};
      hid(this, "_", { type: String(type), bubbles: !!o.bubbles, cancelable: !!o.cancelable, composed: !!o.composed, target: null, cur: null, phase: 0, no: false, stop: false, halt: false, path: [], time: now(), real: false });
    }
    get type() { return this._.type; }
    get bubbles() { return this._.bubbles; }
    get cancelable() { return this._.cancelable; }
    get composed() { return this._.composed; }
    get target() { return this._.target; }
    get srcElement() { return this._.target; }
    get currentTarget() { return this._.cur; }
    get eventPhase() { return this._.phase; }
    get defaultPrevented() { return this._.no; }
    get timeStamp() { return this._.time; }
    get isTrusted() { return this._.real; }
    get returnValue() { return !this._.no; }
    set returnValue(v) { if (!v) this.preventDefault(); }
    get cancelBubble() { return this._.stop; }
    set cancelBubble(v) { if (v) this._.stop = true; }
    preventDefault() { if (this._.cancelable && !this._.passive) this._.no = true; }
    stopPropagation() { this._.stop = true; }
    stopImmediatePropagation() { this._.stop = this._.halt = true; }
    composedPath() { return this._.path.slice(); }
    initEvent(t, b, c) { this._.type = String(t); this._.bubbles = !!b; this._.cancelable = !!c; }
  }
  give(Event, { NONE: 0, CAPTURING_PHASE: 1, AT_TARGET: 2, BUBBLING_PHASE: 3 });
  const sub = (name, up, fields) => {
    const C = { [name]: class extends up { constructor(t, o) { super(t, o); const v = this._; for (const k in fields) v[k] = o && o[k] !== undefined ? o[k] : fields[k]; } } }[name];
    for (const k in fields) def(C.prototype, k, { get() { return this._[k]; }, configurable: true, enumerable: false });
    return C;
  };
  const CustomEvent = sub("CustomEvent", Event, { detail: null });
  give(CustomEvent.prototype, { initCustomEvent(t, b, c, d) { this.initEvent(t, b, c); this._.detail = d; } });
  const UIEvent = sub("UIEvent", Event, { view: null, detail: 0, which: 0 });
  const MODS = { ctrlKey: false, shiftKey: false, altKey: false, metaKey: false };
  const MouseEvent = sub("MouseEvent", UIEvent, { ...MODS, screenX: 0, screenY: 0, clientX: 0, clientY: 0, button: 0, buttons: 0, relatedTarget: null, movementX: 0, movementY: 0 });
  give(MouseEvent.prototype, {
    get pageX() { return this._.clientX; }, get pageY() { return this._.clientY + scrolled(); }, get x() { return this._.clientX; }, get y() { return this._.clientY; },
    get offsetX() { const r = this._.target && this._.target.getBoundingClientRect ? this._.target.getBoundingClientRect() : { x: 0 }; return this._.clientX - r.x; },
    get offsetY() { const r = this._.target && this._.target.getBoundingClientRect ? this._.target.getBoundingClientRect() : { y: 0 }; return this._.clientY - r.y; },
    getModifierState(k) { return !!this._[{ Control: "ctrlKey", Shift: "shiftKey", Alt: "altKey", Meta: "metaKey" }[k]]; }
  });
  const PointerEvent = sub("PointerEvent", MouseEvent, { pointerId: 1, width: 1, height: 1, pressure: 0, pointerType: "mouse", isPrimary: true });
  const WheelEvent = sub("WheelEvent", MouseEvent, { deltaX: 0, deltaY: 0, deltaZ: 0, deltaMode: 0 });
  const KeyboardEvent = sub("KeyboardEvent", UIEvent, { ...MODS, key: "", code: "", location: 0, repeat: false, isComposing: false, keyCode: 0, charCode: 0 });
  const InputEvent = sub("InputEvent", UIEvent, { data: null, inputType: "", isComposing: false });
  const FocusEvent = sub("FocusEvent", UIEvent, { relatedTarget: null });
  const SubmitEvent = sub("SubmitEvent", Event, { submitter: null });
  const MessageEvent = sub("MessageEvent", Event, { data: null, origin: "", lastEventId: "", source: null, ports: [] });
  const ProgressEvent = sub("ProgressEvent", Event, { lengthComputable: false, loaded: 0, total: 0 });
  const ErrorEvent = sub("ErrorEvent", Event, { message: "", filename: "", lineno: 0, colno: 0, error: null });
  const HashChangeEvent = sub("HashChangeEvent", Event, { oldURL: "", newURL: "" });
  const PopStateEvent = sub("PopStateEvent", Event, { state: null });
  const StorageEvent = sub("StorageEvent", Event, { key: null, oldValue: null, newValue: null, url: "", storageArea: null });
  const PageTransitionEvent = sub("PageTransitionEvent", Event, { persisted: false });
  const TransitionEvent = sub("TransitionEvent", Event, { propertyName: "", elapsedTime: 0, pseudoElement: "" });
  const AnimationEvent = sub("AnimationEvent", Event, { animationName: "", elapsedTime: 0, pseudoElement: "" });
  const PromiseRejectionEvent = sub("PromiseRejectionEvent", Event, { promise: null, reason: undefined });
  const handlerOf = (t, type) => {
    const o = t[ON];
    if (o && type in o) return o[type];
    if (t.nodeType !== 1) return null;
    const src = t.getAttribute("on" + type);
    if (!src) return null;
    if (!t[ON]) hid(t, ON, {});
    let f = null;
    try { f = new Function("event", src); } catch (e) { say(e); }
    return t[ON][type] = f;
  };
  const fireAt = (t, e, capture, both) => {
    const v = e._;
    v.cur = t;
    const l = t[LIS] && t[LIS][v.type];
    if (!capture || both) {
      const h = handlerOf(t, v.type);
      if (h && !(l && l.list === "x")) {
        const was = G.event; hid(G, "event", e);
        const r = v.type === "error" && t === G && v.message !== undefined ? safe(h, t, v.message, v.filename, v.lineno, v.colno, v.error) : safe(h, t, e);
        hid(G, "event", was);
        if (r === false || (r && v.type === "beforeunload")) e.preventDefault();
      }
    }
    if (!l) return;
    for (const x of l.slice()) {
      if (v.halt) break;
      if (x.gone || (!both && x.capture !== capture)) continue;
      if (x.once) t.removeEventListener(v.type, x.f, x.capture);
      v.passive = x.passive;
      const was = G.event; hid(G, "event", e);
      if (typeof x.f === "function") safe(x.f, t, e); else if (x.f && typeof x.f.handleEvent === "function") safe(x.f.handleEvent, x.f, e);
      hid(G, "event", was);
      v.passive = false;
    }
  };
  const send = (t, e, real) => {
    const v = e._, path = v.path = [];
    v.target = t; v.real = !!real;
    for (let p = t; p; p = p.nodeType ? p.nodeType === 9 ? (p === D && v.type !== "load" ? G : null) : p.parentNode : null) path.push(p);
    v.phase = 1;
    for (let i = path.length - 1; i > 0 && !v.stop; i--) fireAt(path[i], e, true, false);
    v.phase = 2;
    if (!v.stop) fireAt(t, e, false, true);
    v.phase = 3;
    if (v.bubbles) for (let i = 1; i < path.length && !v.stop; i++) fireAt(path[i], e, false, false);
    v.phase = 0; v.cur = null; v.stop = v.halt = false;
    return !v.no;
  };
  const fire = (t, type, o = {}, C = Event) => send(t, new C(type, o), true);
  class EventTarget {
    addEventListener(type, f, o) {
      if (f == null) return;
      if (!this[LIS]) hid(this, LIS, {});
      type = String(type);
      const c = typeof o === "object" && o ? !!o.capture : !!o, l = own(this[LIS], type) ? this[LIS][type] : (this[LIS][type] = []);
      if (l.some(x => x.f === f && x.capture === c)) return;
      const x = { f, capture: c, once: !!(o && o.once), passive: !!(o && o.passive), gone: false };
      if (o && o.signal) { if (o.signal.aborted) return; o.signal.addEventListener("abort", () => this.removeEventListener(type, f, c)); }
      l.push(x);
    }
    removeEventListener(type, f, o) {
      const c = typeof o === "object" && o ? !!o.capture : !!o, l = this[LIS] && own(this[LIS], type) && this[LIS][type];
      const i = l ? l.findIndex(x => x.f === f && x.capture === c) : -1;
      if (i >= 0) { l[i].gone = true; l.splice(i, 1); }
    }
    dispatchEvent(e) {
      if (!(e instanceof Event)) throw new TypeError("that isn't an event");
      if (e.type !== "click" || this.nodeType !== 1 || !(e instanceof MouseEvent)) return send(this, e, false);
      return ticks(this, () => { const r = send(this, e, false); if (r) acts(this); return r; });
    }
  }
  const handlers = (proto, names) => {
    for (const n of names.split(" ")) def(proto, "on" + n, {
      get() { return handlerOf(this, n); },
      set(f) { if (!this[ON]) hid(this, ON, {}); this[ON][n] = typeof f === "function" || (f && typeof f === "object") ? f : null; },
      configurable: true, enumerable: true
    });
  };
  const EVS = "abort animationend animationiteration animationstart blur cancel canplay change click close contextmenu copy cut dblclick drag dragend dragenter dragleave dragover dragstart drop ended error focus input invalid keydown keypress keyup load loadeddata loadedmetadata loadstart mousedown mouseenter mouseleave mousemove mouseout mouseover mouseup paste pause play playing pointerdown pointerup pointermove pointerover pointerout pointercancel progress reset resize scroll select submit timeupdate toggle touchcancel touchend touchmove touchstart transitionend wheel";

  // ---- lists ----
  const AP = Array.prototype;
  const listy = name => {
    const C = { [name]: class {} }[name];
    give(C.prototype, { item(i) { return this[i >>> 0] || null; }, forEach: AP.forEach, entries: AP.entries, keys: AP.keys, values: AP.values, [Symbol.iterator]: AP[Symbol.iterator] });
    return C;
  };
  const NodeList = listy("NodeList"), HTMLCollection = listy("HTMLCollection"), DOMTokenList = listy("DOMTokenList"), NamedNodeMap = listy("NamedNodeMap");
  const named = (l, k) => { for (let i = 0; i < l.length; i++) if (l[i].getAttribute("id") === k || l[i].getAttribute("name") === k) return l[i]; return null; };
  give(HTMLCollection.prototype, { namedItem(k) { return named(this, k); } });
  delete HTMLCollection.prototype.forEach;
  const still = a => Object.setPrototypeOf(a, NodeList.prototype);
  const SEEN = Symbol("seen");
  const alive = (find, C) => {            // it follows the page
    const t = Object.setPrototypeOf([], C.prototype);
    let seen = -1;
    const fresh = () => { const c = N.count(); if (c !== seen) { seen = c; t.length = 0; const a = find(); for (let i = 0; i < a.length; i++) t[i] = a[i]; } };
    return new Proxy(t, {
      get(t, k) {
        fresh();
        const v = Reflect.get(t, k);
        return v === undefined && typeof k === "string" && C === HTMLCollection ? named(t, k) || undefined : v;
      },
      has(t, k) { fresh(); return k in t; },
      ownKeys(t) { fresh(); return Reflect.ownKeys(t); },
      getOwnPropertyDescriptor(t, k) { fresh(); return own(t, k); }
    });
  };

  // ---- nodes ----
  class Node extends EventTarget {
    get childNodes() { return alive(() => this._nodes, NodeList); }
    get ownerDocument() { return this.nodeType === 9 ? null : docOf(this); }
    get baseURI() { return writeURL(baseOf()); }
    hasChildNodes() { return this.firstChild !== null; }
    appendChild(c) { return this.insertBefore(c, null); }
    getRootNode() { return this._top(); }
    isSameNode(o) { return this === o; }
    isEqualNode(o) { return !!o && this.nodeType === o.nodeType && (this.nodeType === 1 ? this._outer === o._outer : this.nodeValue === o.nodeValue && this.childNodes.length === o.childNodes.length); }
    normalize() { let c = this.firstChild; while (c) { const n = c.nextSibling; if (c.nodeType === 3) { if (!c.data) this.removeChild(c); else if (n && n.nodeType === 3) { c.data += n.data; this.removeChild(n); continue; } } else if (c.nodeType === 1) c.normalize(); c = n; } }
    lookupNamespaceURI() { return XHTML; }
  }
  take(Node.prototype, "insertBefore", "removeChild", "replaceChild", "contains", "compareDocumentPosition", "parentNode", "parentElement", "firstChild", "lastChild", "nextSibling", "previousSibling", "nodeType", "nodeName", "isConnected", "nodeValue", "textContent", "_nodes", "_top", "_outer", "_svg");
  const XHTML = "http://www.w3.org/1999/xhtml", SVG = "http://www.w3.org/2000/svg";
  const cloneRaw = own(node, "cloneNode").value;
  give(Node.prototype, { cloneNode(deep) { const c = cloneRaw.call(this, deep); if (defs.size) upgrade(c); return c; } });
  const KIND = { ELEMENT_NODE: 1, ATTRIBUTE_NODE: 2, TEXT_NODE: 3, CDATA_SECTION_NODE: 4, PROCESSING_INSTRUCTION_NODE: 7, COMMENT_NODE: 8, DOCUMENT_NODE: 9, DOCUMENT_TYPE_NODE: 10, DOCUMENT_FRAGMENT_NODE: 11, DOCUMENT_POSITION_DISCONNECTED: 1, DOCUMENT_POSITION_PRECEDING: 2, DOCUMENT_POSITION_FOLLOWING: 4, DOCUMENT_POSITION_CONTAINS: 8, DOCUMENT_POSITION_CONTAINED_BY: 16, DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC: 32 };
  give(Node, KIND); give(Node.prototype, KIND);
  const nodeOf = a => {                   // nodes and words, as append takes them
    const one = x => x instanceof Node ? x : N.text(String(x), false);
    if (a.length === 1) return one(a[0]);
    const f = N.frag(false);
    for (const x of a) f.appendChild(one(x));
    return f;
  };
  const parenty = {
    get children() { return alive(() => this._children, HTMLCollection); },
    append(...a) { this.insertBefore(nodeOf(a), null); },
    prepend(...a) { this.insertBefore(nodeOf(a), this.firstChild); },
    replaceChildren(...a) { const n = nodeOf(a); this.textContent = ""; while (this.firstChild) this.removeChild(this.firstChild); this.insertBefore(n, null); },
    querySelectorAll(s) { return still(this._all(s)); }
  };
  const parentTakes = o => { give(o, parenty); take(o, "querySelector", "firstElementChild", "lastElementChild", "childElementCount", "_children", "_all"); };
  const childy = {
    before(...a) { const p = this.parentNode; if (p) p.insertBefore(nodeOf(a), this); },
    after(...a) { const p = this.parentNode; if (p) { let n = this.nextSibling; while (n && a.includes(n)) n = n.nextSibling; p.insertBefore(nodeOf(a), n); } },
    replaceWith(...a) { const p = this.parentNode; if (p) { let n = this.nextSibling; while (n && a.includes(n)) n = n.nextSibling; const m = nodeOf(a); if (this.parentNode === p) p.removeChild(this); p.insertBefore(m, n); } }
  };
  class CharacterData extends Node {
    get length() { return this.data.length; }
    appendData(s) { this.data += s; }
    deleteData(a, n) { this.replaceData(a, n, ""); }
    insertData(a, s) { this.replaceData(a, 0, s); }
    replaceData(a, n, s) { const d = this.data; this.data = d.slice(0, a) + s + d.slice(a + n); }
    substringData(a, n) { return this.data.substr(a, n); }
  }
  take(CharacterData.prototype, "data", "remove", "nextElementSibling", "previousElementSibling");
  give(CharacterData.prototype, childy);
  class Text extends CharacterData {
    constructor(s = "") { return Object.setPrototypeOf(N.text(s, false), new.target.prototype); }
    get wholeText() { return this.data; }
    splitText(i) { const d = this.data, t = N.text(d.slice(i), false); this.data = d.slice(0, i); if (this.parentNode) this.parentNode.insertBefore(t, this.nextSibling); return t; }
  }
  class Comment extends CharacterData { constructor(s = "") { return Object.setPrototypeOf(N.text(s, true), new.target.prototype); } }
  class DocumentFragment extends Node { constructor() { return Object.setPrototypeOf(N.frag(false), new.target.prototype); } }
  parentTakes(DocumentFragment.prototype);
  class ShadowRoot extends DocumentFragment {}
  take(DocumentFragment.prototype, "getElementById");
  P["#text"] = Text.prototype; P["#comment"] = Comment.prototype; P["#fragment"] = DocumentFragment.prototype;

  // ---- elements ----
  const split = s => s ? s.split(/[ \t\n\f\r]+/).filter(x => x) : [];
  const tokens = (el, attr) => {
    const get = () => [...new Set(split(el.getAttribute(attr)))], set = l => el.setAttribute(attr, l.join(" "));
    const check = t => { if (t === "") throw err("SyntaxError", "a class can't be empty"); if (/\s/.test(t)) throw err("InvalidCharacterError", "a class can't have spaces in it"); return t; };
    const base = give(Object.create(DOMTokenList.prototype), {
      add(...a) { const l = get(), n = l.length; for (const t of a) if (!l.includes(check(String(t)))) l.push(String(t)); if (l.length !== n || el.getAttribute(attr) === null) set(l); },
      remove(...a) { a = a.map(t => check(String(t))); const l = get(), m = l.filter(t => !a.includes(t)); if (m.length !== l.length) set(m); },
      toggle(t, on) { t = check(String(t)); const has = get().includes(t); if (has ? on === true : on === false) return has; if (has) this.remove(t); else this.add(t); return !has; },
      contains(t) { return get().includes(String(t)); },
      replace(a, b) { const l = get(), i = l.indexOf(String(a)); if (i < 0) return false; l[i] = String(b); set([...new Set(l)]); return true; },
      supports() { return true; },
      toString() { return el.getAttribute(attr) || ""; }
    });
    def(base, "value", { get() { return el.getAttribute(attr) || ""; }, set(v) { el.setAttribute(attr, v); }, configurable: true });
    const t = Object.setPrototypeOf([], base);
    const fresh = () => { const a = get(); t.length = 0; for (let i = 0; i < a.length; i++) t[i] = a[i]; };
    return new Proxy(t, { get(t, k) { if (k === "length" || (typeof k === "string" && k >= "0" && k < ":") || typeof k === "symbol" || k === "forEach" || k === "item" || k === "values" || k === "entries") fresh(); return Reflect.get(t, k); }, ownKeys(t) { fresh(); return Reflect.ownKeys(t); } });
  };
  const KEEP = Symbol("kept");
  const kept = (el, k, make) => { let m = el[KEEP]; if (!m) hid(el, KEEP, m = {}); return m[k] || (m[k] = make()); };
  const kebab = s => s.replace(/[A-Z]/g, c => "-" + c.toLowerCase());
  const camel = s => s.replace(/-([a-z])/g, (m, c) => c.toUpperCase());
  class Attr {
    constructor(el, name) { hid(this, "ownerElement", el); hid(this, "name", name); }
    get value() { return this.ownerElement.getAttribute(this.name) || ""; }
    set value(v) { this.ownerElement.setAttribute(this.name, v); }
    get nodeValue() { return this.value; }
    get nodeName() { return this.name; }
    get localName() { return this.name.replace(/^.*:/, ""); }
    get nodeType() { return 2; }
    get specified() { return true; }
    get namespaceURI() { return null; }
  }
  class DOMRect {
    constructor(x = 0, y = 0, w = 0, h = 0) { this.x = x; this.y = y; this.width = w; this.height = h; }
    get left() { return this.x; } get top() { return this.y; } get right() { return this.x + this.width; } get bottom() { return this.y + this.height; }
    toJSON() { return { x: this.x, y: this.y, width: this.width, height: this.height, left: this.left, top: this.top, right: this.right, bottom: this.bottom }; }
  }
  const scrolled = () => N.view(false)[2];
  const boxOf = el => { if (el === D.documentElement || el === D.body) { const v = N.view(true); return [0, 0, v[3], v[4]]; } return N.box(el) || [0, 0, 0, 0]; };
  const where = (el, pos, n) => {
    if (pos === "beforebegin") { if (el.parentNode) el.parentNode.insertBefore(n, el); }
    else if (pos === "afterbegin") el.insertBefore(n, el.firstChild);
    else if (pos === "beforeend") el.insertBefore(n, null);
    else if (pos === "afterend") { if (el.parentNode) el.parentNode.insertBefore(n, el.nextSibling); }
    else throw err("SyntaxError", "there is no place called " + pos);
  };
  class Element extends Node {
    get namespaceURI() { return this._svg() ? SVG : XHTML; }
    get prefix() { return null; }
    get id() { return this.getAttribute("id") || ""; } set id(v) { this.setAttribute("id", v); }
    get className() { return this.getAttribute("class") || ""; } set className(v) { this.setAttribute("class", v); }
    get slot() { return this.getAttribute("slot") || ""; } set slot(v) { this.setAttribute("slot", v); }
    get classList() { return kept(this, "class", () => tokens(this, "class")); } set classList(v) { this.className = v; }
    get attributes() {
      const el = this, all = el.getAttributeNames().map(n => new Attr(el, n)), l = Object.setPrototypeOf(all.slice(), NamedNodeMap.prototype);
      give(l, { getNamedItem(n) { return el.getAttributeNode(n); }, removeNamedItem(n) { el.removeAttribute(n); }, setNamedItem(a) { el.setAttribute(a.name, a.value); } });
      for (const a of all) if (!(a.name in l)) hid(l, a.name, a);
      return l;
    }
    getAttributeNode(n) { return this.hasAttribute(n) ? new Attr(this, String(n).toLowerCase()) : null; }
    setAttributeNode(a) { this.setAttribute(a.name, a.value); return null; }
    hasAttributes() { return this.getAttributeNames().length > 0; }
    getAttributeNS(x, n) { const v = this.getAttribute(n); return v === null && x && /xlink/.test(x) ? this.getAttribute("xlink:" + n) : v; }
    setAttributeNS(x, n, v) { this.setAttribute(n, v); }
    removeAttributeNS(x, n) { this.removeAttribute(n); }
    hasAttributeNS(x, n) { return this.hasAttribute(n); }
    toggleAttribute(n, on) { const has = this.hasAttribute(n); if (on === undefined ? has : !on) { this.removeAttribute(n); return false; } if (!has) this.setAttribute(n, ""); return true; }
    get outerHTML() { return this._outer; }
    set outerHTML(h) { const p = this.parentNode; if (p) p.replaceChild(N.piece(h, p), this); }
    insertAdjacentHTML(pos, h) { pos = pos.toLowerCase(); where(this, pos, N.piece(h, pos === "beforebegin" || pos === "afterend" ? this.parentNode : this)); }
    insertAdjacentElement(pos, e) { where(this, pos.toLowerCase(), e); return e; }
    insertAdjacentText(pos, t) { where(this, pos.toLowerCase(), N.text(t, false)); }
    getElementsByTagName(t) { return alive(() => this._tags(t), HTMLCollection); }
    getElementsByTagNameNS(x, t) { return alive(() => this._tags(t), HTMLCollection); }
    getElementsByClassName(c) { return alive(() => this._classes(c), HTMLCollection); }
    webkitMatchesSelector(s) { return this.matches(s); }
    getBoundingClientRect() { const b = boxOf(this); return new DOMRect(b[0], b[1] - scrolled(), b[2], b[3]); }
    getClientRects() { const b = this === D.documentElement || this === D.body ? boxOf(this) : N.box(this); return b ? [new DOMRect(b[0], b[1] - scrolled(), b[2], b[3])] : []; }
    checkVisibility() { return !!N.box(this); }
    get clientWidth() { return this === D.documentElement ? N.view(false)[0] : boxOf(this)[2]; }
    get clientHeight() { return this === D.documentElement ? N.view(false)[1] : boxOf(this)[3]; }
    get clientLeft() { return 0; } get clientTop() { return 0; }
    get scrollWidth() { return this === D.documentElement || this === D.body ? N.view(true)[3] : boxOf(this)[2]; }
    get scrollHeight() { return this === D.documentElement || this === D.body ? N.view(true)[4] : boxOf(this)[3]; }
    get scrollTop() { return this === D.documentElement || this === D.body ? scrolled() : 0; }
    set scrollTop(y) { if (this === D.documentElement || this === D.body) N.scroll(y); }
    get scrollLeft() { return 0; } set scrollLeft(x) {}
    scrollIntoView() { N.scroll(boxOf(this)[1]); }
    scrollTo(x, y) { if (this === D.documentElement || this === D.body) G.scrollTo(x, y); }
    scrollBy() {} scroll() {}
    requestFullscreen() { return Promise.reject(new TypeError("a page can't fill the screen here")); }
    animate() { const a = new EventTarget(); Object.assign(a, { finished: Promise.resolve(a), playState: "finished", play() {}, pause() {}, cancel() {}, finish() {}, reverse() {}, commitStyles() {}, onfinish: null, currentTime: 0 }); G.setTimeout(() => { if (typeof a.onfinish === "function") a.onfinish({ target: a }); fire(a, "finish"); }, 0); return a; }
    getAnimations() { return []; }
    setPointerCapture() {} releasePointerCapture() {} hasPointerCapture() { return false; }
    get shadowRoot() { return null; }
    get assignedSlot() { return null; }
  }
  take(Element.prototype, "remove", "getAttribute", "setAttribute", "removeAttribute", "hasAttribute", "getAttributeNames", "matches", "closest", "tagName", "localName", "innerHTML", "nextElementSibling", "previousElementSibling", "_tags", "_classes");
  parentTakes(Element.prototype);
  give(Element.prototype, childy);

  const rawStyle = el => { const s = N.style(el); hid(s, "_of", el); return s; };
  class CSSStyleDeclaration {
    getPropertyValue(k) { return N.styleGet(this, String(k)); }
    getPropertyPriority(k) { const m = new RegExp("(?:^|;)\\s*" + String(k).replace(/[^\w-]/g, "") + "\\s*:[^;]*!\\s*important", "i").exec(this.cssText); return m ? "important" : ""; }
    setProperty(k, v, p) { N.stylePut(this, String(k), v === null ? "" : v, p === "important"); }
    removeProperty(k) { const v = N.styleGet(this, String(k)); N.stylePut(this, String(k), ""); return v; }
    get cssText() { return this._of.getAttribute("style") || ""; }
    set cssText(v) { this._of.setAttribute("style", v); }
    get length() { return N.styleNames(this).length; }
    item(i) { return N.styleNames(this)[i] || ""; }
    get parentRule() { return null; }
    [Symbol.iterator]() { return N.styleNames(this)[Symbol.iterator](); }
  }
  P["#style"] = CSSStyleDeclaration.prototype;
  const styled = {
    get style() { return kept(this, "style", () => rawStyle(this)); }, set style(v) { this.setAttribute("style", v); },
    get dataset() {
      const el = this;
      return kept(el, "data", () => new Proxy({}, {
        get(t, k) { if (typeof k !== "string") return undefined; const v = el.getAttribute("data-" + kebab(k)); return v === null ? undefined : v; },
        set(t, k, v) { el.setAttribute("data-" + kebab(k), v); return true; },
        has(t, k) { return typeof k === "string" && el.hasAttribute("data-" + kebab(k)); },
        deleteProperty(t, k) { el.removeAttribute("data-" + kebab(k)); return true; },
        ownKeys() { return el.getAttributeNames().filter(n => n.startsWith("data-")).map(n => camel(n.slice(5))); },
        getOwnPropertyDescriptor(t, k) { const v = el.getAttribute("data-" + kebab(k)); return v === null ? undefined : { value: v, writable: true, enumerable: true, configurable: true }; }
      }));
    },
    get tabIndex() { const t = parseInt(this.getAttribute("tabindex")); return isNaN(t) ? /^(A|BUTTON|INPUT|SELECT|TEXTAREA)$/.test(this.tagName) ? 0 : -1 : t; }, set tabIndex(v) { this.setAttribute("tabindex", v); },
    focus() { if (active !== this) { focusOn(this); N.focus(this); } },
    blur() { if (active === this) { focusOn(null); N.focus(null); } }
  };
  class SVGElement extends Element { get className() { return { baseVal: this.getAttribute("class") || "", animVal: this.getAttribute("class") || "" }; } set className(v) { this.setAttribute("class", v); } get ownerSVGElement() { return this.parentElement ? this.parentElement.closest("svg") : null; } getBBox() { const b = boxOf(this); return new DOMRect(0, 0, b[2], b[3]); } }
  give(SVGElement.prototype, styled);
  handlers(SVGElement.prototype, EVS);
  P["#svg"] = SVGElement.prototype;
  const defs = new Map();
  let rising = null;
  class HTMLElement extends Element {
    constructor() {
      let el = rising;
      rising = null;
      if (!el) { for (const [n, d] of defs) if (d.C === new.target) { el = N.create(n, false); hid(el, UP, d); } if (!el) throw new TypeError("Illegal constructor"); }
      return Object.setPrototypeOf(el, new.target.prototype);
    }
    get innerText() { return wordsOf(this); }
    set innerText(v) { v = String(v); if (!/\n/.test(v)) { this.textContent = v; return; } this.textContent = ""; v.split("\n").forEach((l, i) => { if (i) this.appendChild(N.create("br", false)); if (l) this.appendChild(N.text(l, false)); }); }
    get outerText() { return wordsOf(this); }
    get offsetWidth() { return boxOf(this)[2]; } get offsetHeight() { return boxOf(this)[3]; }
    get offsetLeft() { return boxOf(this)[0]; } get offsetTop() { return boxOf(this)[1]; }
    get offsetParent() { return N.box(this) ? D.body : null; }
    get isContentEditable() { return false; }
    get hidden() { return this.hasAttribute("hidden"); } set hidden(v) { this.toggleAttribute("hidden", !!v); }
    get draggable() { return this.getAttribute("draggable") === "true"; } set draggable(v) { this.setAttribute("draggable", v); }
    click() { if (!this.disabled) this.dispatchEvent(new MouseEvent("click", { bubbles: true, cancelable: true, composed: true, view: G })); }
    attachInternals() { return { setFormValue() {}, setValidity() {}, states: new Set() }; }
    showPopover() {} hidePopover() {} togglePopover() {}
  }
  const UP = Symbol("custom");
  give(HTMLElement.prototype, styled);
  handlers(HTMLElement.prototype, EVS);
  const wordsOf = el => {
    const BL = /^(ADDRESS|ARTICLE|ASIDE|BLOCKQUOTE|DD|DIV|DL|DT|FIELDSET|FIGURE|FOOTER|FORM|H[1-6]|HEADER|HR|LI|MAIN|NAV|OL|P|PRE|SECTION|TABLE|TR|UL)$/;
    let s = "";
    const go = n => {
      for (let c = n.firstChild; c; c = c.nextSibling) {
        if (c.nodeType === 3) s += n.tagName === "PRE" ? c.data : c.data.replace(/[ \t\n\r]+/g, " ");
        else if (c.nodeType === 1 && !/^(SCRIPT|STYLE|TEMPLATE|NOSCRIPT)$/.test(c.tagName) && !c.hasAttribute("hidden") && !/display:\s*none/.test(c.getAttribute("style") || "")) {
          const b = BL.test(c.tagName);
          if (b && s && !s.endsWith("\n")) s += "\n";
          if (c.tagName === "BR") s += "\n"; else go(c);
          if (b && s && !s.endsWith("\n")) s += "\n";
          if (c.tagName === "TD" || c.tagName === "TH") s += "\t";
        }
      }
    };
    go(el);
    return s.replace(/[ \t]*\n[ \t]*/g, "\n").trim();
  };
  // what each kind of element answers from its attributes: words, addresses (@), yes or no (?), numbers (#)
  const reflect = (proto, list) => {
    for (const w of list.split(" ")) {
      const k = /^[@?#]/.test(w) ? w[0] : "", [p, a = p.toLowerCase()] = w.slice(k ? 1 : 0).split("=");
      def(proto, p, {
        get() { const v = this.getAttribute(a); return k === "?" ? v !== null : k === "#" ? parseInt(v) || 0 : k === "@" ? v === null ? "" : full(v) : v === null ? "" : v; },
        set(v) { if (k === "?") this.toggleAttribute(a, !!v); else this.setAttribute(a, v); },
        configurable: true, enumerable: true
      });
    }
  };
  reflect(HTMLElement.prototype, "title lang dir accessKey autocapitalize nonce enterKeyHint inputMode contentEditable spellcheck translate ?inert popover");
  const ARIA = "role ariaLabel=aria-label ariaHidden=aria-hidden ariaExpanded=aria-expanded ariaChecked=aria-checked ariaSelected=aria-selected ariaDisabled=aria-disabled ariaCurrent=aria-current ariaPressed=aria-pressed ariaValueNow=aria-valuenow";
  reflect(Element.prototype, ARIA);
  for (const w of ARIA.split(" ")) { const p = w.split("=")[0], d = own(Element.prototype, p), g = d.get, a = w.split("=")[1] || p; d.get = function () { return this.hasAttribute(a) ? g.call(this) : null; }; d.set = function (v) { if (v === null) this.removeAttribute(a); else this.setAttribute(a, v); }; def(Element.prototype, p, d); }
  P["#html"] = HTMLElement.prototype;
  const kind = (name, tags, list, more) => {
    const C = { [name]: class extends HTMLElement {} }[name];
    if (list) reflect(C.prototype, list);
    if (more) give(C.prototype, more);
    for (const t of tags.split(" ")) if (t) P[t] = C.prototype;
    klass(C);
    return C;
  };
  const byTag = (el, t) => alive(() => el._tags(t), HTMLCollection);
  klass(EventTarget, Event, CustomEvent, UIEvent, MouseEvent, PointerEvent, WheelEvent, KeyboardEvent, InputEvent, FocusEvent, SubmitEvent, MessageEvent, ProgressEvent, ErrorEvent, HashChangeEvent, PopStateEvent, StorageEvent, PageTransitionEvent, TransitionEvent, AnimationEvent, PromiseRejectionEvent,
    NodeList, HTMLCollection, DOMTokenList, NamedNodeMap, Node, CharacterData, Text, Comment, DocumentFragment, ShadowRoot, Attr, DOMRect, Element, SVGElement, HTMLElement, CSSStyleDeclaration, URL, URLSearchParams, DOMException);
  hid(G, "DOMRectReadOnly", DOMRect);
  kind("HTMLUnknownElement", "#unknown");
  for (const t of "abbr address article aside b bdi bdo center cite code dd dfn dt em figcaption figure footer header hgroup i kbd main mark nav noscript noframes rp rt ruby s samp search section small strike strong sub summary sup tt u var wbr acronym big nobr basefont".split(" ")) P[t] = HTMLElement.prototype;
  kind("HTMLHtmlElement", "html"); kind("HTMLHeadElement", "head"); kind("HTMLDivElement", "div", "align"); kind("HTMLSpanElement", "span"); kind("HTMLParagraphElement", "p", "align");
  kind("HTMLHeadingElement", "h1 h2 h3 h4 h5 h6", "align"); kind("HTMLUListElement", "ul", "type"); kind("HTMLOListElement", "ol", "#start type ?reversed"); kind("HTMLLIElement", "li", "#value"); kind("HTMLDListElement", "dl");
  kind("HTMLPreElement", "pre listing xmp", "#width"); kind("HTMLQuoteElement", "blockquote q", "@cite"); kind("HTMLBRElement", "br"); kind("HTMLHRElement", "hr"); kind("HTMLTimeElement", "time", "dateTime"); kind("HTMLDataElement", "data", "value");
  kind("HTMLMetaElement", "meta", "name content httpEquiv=http-equiv media"); kind("HTMLBaseElement", "base", "@href target"); kind("HTMLMapElement", "map", "name"); kind("HTMLPictureElement", "picture"); kind("HTMLSourceElement", "source", "@src srcset sizes type media");
  kind("HTMLTrackElement", "track", "@src kind label srclang"); kind("HTMLModElement", "ins del", "@cite dateTime"); kind("HTMLFontElement", "font", "color face size"); kind("HTMLSlotElement", "slot", "name", { assignedNodes() { return []; }, assignedElements() { return []; } });
  kind("HTMLBodyElement", "body", "bgColor text link vLink aLink background");
  for (const n of "load beforeunload unload hashchange popstate message resize pageshow pagehide storage online offline".split(" ")) def(P.body, "on" + n, { get() { return G["on" + n]; }, set(f) { G["on" + n] = f; }, configurable: true });
  kind("HTMLTitleElement", "title", "", { get text() { return this.textContent; }, set text(v) { this.textContent = v; } });
  kind("HTMLTemplateElement", "template", "", { get content() { return this._content(); } });
  take(P.template, "_content");
  const sheet = el => kept(el, "sheet", () => {
    const rules = [];
    return give(new CSSStyleSheet(0), {
      get cssRules() { return rules; }, get rules() { return rules; }, ownerNode: el,
      insertRule(t, i = 0) { const n = N.text(t + "\n", false); el.insertBefore(n, i < rules.length ? rules[i]._n : rules.length ? rules[rules.length - 1]._n.nextSibling : null); const r = { cssText: t, selectorText: t.slice(0, t.indexOf("{")).trim(), type: 1, style: {} }; hid(r, "_n", n); rules.splice(i, 0, r); return i; },
      deleteRule(i) { const r = rules.splice(i, 1)[0]; if (r) r._n.remove(); },
      addRule(s, t) { this.insertRule(s + "{" + t + "}", rules.length); return -1; }
    });
  });
  class CSSStyleSheet { constructor() { hid(this, "disabled", false); } get cssRules() { return []; } get href() { return null; } get type() { return "text/css"; } insertRule() { return 0; } deleteRule() {} replaceSync() {} replace() { return Promise.resolve(this); } }
  klass(CSSStyleSheet);
  kind("HTMLStyleElement", "style", "media type", { get sheet() { return sheet(this); }, disabled: false });
  kind("HTMLLinkElement", "link", "@href rel media type as sizes crossOrigin=crossorigin hreflang integrity referrerPolicy ?disabled", { get sheet() { return null; }, get relList() { return kept(this, "rel", () => tokens(this, "rel")); } });
  kind("HTMLScriptElement", "script", "@src type charset ?defer ?noModule crossOrigin=crossorigin integrity referrerPolicy event htmlFor=for", {
    get text() { return this.textContent; }, set text(v) { this.textContent = v; },
    get async() { const k = this[KEEP]; return k && "async" in k ? k.async : this.hasAttribute("async"); }, set async(v) { kept(this, "x", () => 1); this[KEEP].async = !!v; this.toggleAttribute("async", !!v); }
  });
  hid(G.HTMLScriptElement, "supports", t => t === "classic");
  const linky = {};
  for (const k of ["protocol", "host", "hostname", "port", "pathname", "search", "hash", "username", "password", "origin"]) def(linky, k, {
    get() { const u = this.hasAttribute("href") ? URL.parse(this.href) : null; return u ? u[k] : k === "protocol" ? ":" : ""; },
    set(v) { const u = URL.parse(this.href); if (u && k !== "origin") { u[k] = v; this.href = u.href; } }, configurable: true, enumerable: true
  });
  give(linky, { toString() { return this.href; }, get relList() { return kept(this, "rel", () => tokens(this, "rel")); } });
  kind("HTMLAnchorElement", "a", "@href target rel download type hreflang name ping referrerPolicy", linky);
  give(P.a, { get text() { return this.textContent; }, set text(v) { this.textContent = v; } });
  kind("HTMLAreaElement", "area", "@href target rel alt coords shape", linky);
  const loaded = el => { if (el.getAttribute("src")) later(() => fire(el, "load")); };
  const Img = kind("HTMLImageElement", "img", "alt srcset sizes crossOrigin=crossorigin useMap ?isMap loading decoding name align border fetchPriority referrerPolicy", {
    get src() { const v = this.getAttribute("src"); return v === null ? "" : full(v); }, set src(v) { this.setAttribute("src", v); loaded(this); },
    get currentSrc() { return this.src; }, get complete() { return true; }, decode() { return Promise.resolve(); },
    get width() { return parseInt(this.getAttribute("width")) || boxOf(this)[2]; }, set width(v) { this.setAttribute("width", v); },
    get height() { return parseInt(this.getAttribute("height")) || boxOf(this)[3]; }, set height(v) { this.setAttribute("height", v); },
    get naturalWidth() { return parseInt(this.getAttribute("width")) || boxOf(this)[2] || 1; }, get naturalHeight() { return parseInt(this.getAttribute("height")) || boxOf(this)[3] || 1; }
  });
  hid(G, "Image", function Image(w, h) { const i = N.create("img", false); if (w !== undefined) i.width = w; if (h !== undefined) i.height = h; return i; });
  G.Image.prototype = Img.prototype;
  kind("HTMLIFrameElement", "iframe", "@src name width height srcdoc allow ?allowFullscreen loading sandbox", { get contentWindow() { return null; }, get contentDocument() { return null; } });
  kind("HTMLFrameElement", "frame", "@src name"); kind("HTMLFrameSetElement", "frameset"); kind("HTMLEmbedElement", "embed", "@src type width height"); kind("HTMLObjectElement", "object", "@data type width height name"); kind("HTMLParamElement", "param", "name value");
  kind("HTMLCanvasElement", "canvas", "", { get width() { return parseInt(this.getAttribute("width")) || 300; }, set width(v) { this.setAttribute("width", v); }, get height() { return parseInt(this.getAttribute("height")) || 150; }, set height(v) { this.setAttribute("height", v); }, getContext() { return null; }, toDataURL() { return "data:,"; }, toBlob(f) { later(() => f(null)); } });
  const Media = kind("HTMLMediaElement", "", "@src ?autoplay ?loop ?controls preload crossOrigin=crossorigin ?defaultMuted=muted", {
    play() { return Promise.reject(err("NotSupportedError", "no sounds or films in pages here")); }, pause() {}, load() {}, canPlayType() { return ""; }, get paused() { return true; }, get ended() { return false; }, get duration() { return NaN; }, currentTime: 0, volume: 1, muted: false, playbackRate: 1,
    get readyState() { return 0; }, get networkState() { return 3; }, get buffered() { return { length: 0 }; }, get textTracks() { return []; }, get error() { return null; }, get currentSrc() { return this.src; }
  });
  kind("HTMLVideoElement", "video", "@poster #width #height ?playsInline"); kind("HTMLAudioElement", "audio");
  Object.setPrototypeOf(P.video, Media.prototype); Object.setPrototypeOf(P.audio, Media.prototype);
  hid(G, "Audio", function Audio(s) { const a = N.create("audio", false); if (s !== undefined) a.src = s; return a; });
  kind("HTMLDetailsElement", "details", "?open name");
  kind("HTMLDialogElement", "dialog", "?open", { returnValue: "", show() { this.open = true; }, showModal() { this.open = true; }, close(v) { if (!this.open) return; this.open = false; if (v !== undefined) hid(this, "returnValue", String(v)); later(() => fire(this, "close")); } });
  kind("HTMLProgressElement", "progress", "", { get value() { return parseFloat(this.getAttribute("value")) || 0; }, set value(v) { this.setAttribute("value", v); }, get max() { return parseFloat(this.getAttribute("max")) || 1; }, set max(v) { this.setAttribute("max", v); }, get position() { return this.hasAttribute("value") ? this.value / this.max : -1; } });
  kind("HTMLMeterElement", "meter", "", { get value() { return parseFloat(this.getAttribute("value")) || 0; }, set value(v) { this.setAttribute("value", v); } });

  // tables
  const rowsOf = t => alive(() => t._all(":scope > tr, :scope > thead > tr, :scope > tbody > tr, :scope > tfoot > tr"), HTMLCollection);
  const addRow = (t, i = -1) => { const r = N.create("tr", false), l = t.rows; if (i >= 0 && i < l.length) l[i].parentNode.insertBefore(r, l[i]); else if (t.tagName === "TABLE") { let b = t._all(":scope > tbody").pop(); if (!b) t.appendChild(b = N.create("tbody", false)); b.appendChild(r); } else t.appendChild(r); return r; };
  const part = n => function () { let p = this.querySelector(":scope > " + n); if (!p) this.insertBefore(p = N.create(n, false), n === "tbody" || n === "tfoot" ? null : this.firstChild); return p; };
  kind("HTMLTableElement", "table", "width border align bgColor cellPadding cellSpacing summary", {
    get rows() { return rowsOf(this); }, get tBodies() { return alive(() => this._all(":scope > tbody"), HTMLCollection); }, get tHead() { return this.querySelector(":scope > thead"); }, get tFoot() { return this.querySelector(":scope > tfoot"); }, get caption() { return this.querySelector(":scope > caption"); },
    insertRow(i) { return addRow(this, i); }, deleteRow(i) { const r = this.rows; r[i < 0 ? r.length - 1 : i].remove(); }, createTHead: part("thead"), createTBody() { const b = N.create("tbody", false); this.appendChild(b); return b; }, createTFoot: part("tfoot"), createCaption: part("caption")
  });
  kind("HTMLTableSectionElement", "thead tbody tfoot", "align", { get rows() { return alive(() => this._all(":scope > tr"), HTMLCollection); }, insertRow(i) { return addRow(this, i); }, deleteRow(i) { const r = this.rows; r[i < 0 ? r.length - 1 : i].remove(); } });
  kind("HTMLTableRowElement", "tr", "align bgColor", {
    get cells() { return alive(() => this._all(":scope > td, :scope > th"), HTMLCollection); }, get rowIndex() { const t = this.closest("table"); return t ? AP.indexOf.call(t.rows, this) : -1; }, get sectionRowIndex() { return this.parentNode ? AP.indexOf.call(this.parentNode.rows || [], this) : -1; },
    insertCell(i = -1) { const c = N.create("td", false), l = this.cells; this.insertBefore(c, i >= 0 && i < l.length ? l[i] : null); return c; }, deleteCell(i) { const c = this.cells; c[i < 0 ? c.length - 1 : i].remove(); }
  });
  kind("HTMLTableCellElement", "td th", "align bgColor headers scope abbr width height ?noWrap", { get cellIndex() { return this.parentNode ? AP.indexOf.call(this.parentNode.cells || [], this) : -1; }, get colSpan() { return parseInt(this.getAttribute("colspan")) || 1; }, set colSpan(v) { this.setAttribute("colspan", v); }, get rowSpan() { return parseInt(this.getAttribute("rowspan")) || 1; }, set rowSpan(v) { this.setAttribute("rowspan", v); } });
  kind("HTMLTableColElement", "col colgroup", "#span width"); kind("HTMLTableCaptionElement", "caption");

  // forms
  const FIELDS = "input,select,textarea,button,fieldset,output,object";
  const formOf = el => { const i = el.getAttribute("form"); return i ? D.getElementById(i) : el.parentElement ? el.parentElement.closest("form") : null; };
  const fieldsOf = f => { const l = f._all(FIELDS).filter(e => formOf(e) === f && e.getAttribute("type") !== "image"); if (f.id && f.isConnected) for (const e of D._all("[form]")) if (formOf(e) === f && !l.includes(e) && e.matches(FIELDS)) l.push(e); return l; };
  const OK = ["badInput", "customError", "patternMismatch", "rangeOverflow", "rangeUnderflow", "stepMismatch", "tooLong", "tooShort", "typeMismatch", "valueMissing"];
  const faults = el => {
    const r = {}, v = el.value;
    for (const k of OK) r[k] = false;
    if (!el.disabled) {
      r.customError = !!(el[KEEP] && el[KEEP].bad);
      if (el.required) r.valueMissing = el.type === "checkbox" ? !el.checked : el.type === "radio" ? !(el.form || D)._all("input[type=radio]").some(e => e.name === el.name && e.checked) : v === "";
      if (v && el.tagName === "INPUT") {
        if (el.type === "email") r.typeMismatch = !/^[^\s@]+@[^\s@]+$/.test(v);
        if (el.type === "url") r.typeMismatch = !URL.canParse(v);
        const p = el.getAttribute("pattern");
        if (p) try { r.patternMismatch = !new RegExp("^(?:" + p + ")$", "u").test(v); } catch {}
        if (el.type === "number" || el.type === "range") { const mn = el.getAttribute("min"), mx = el.getAttribute("max"); r.badInput = isNaN(+v); r.rangeUnderflow = mn !== null && mn !== "" && +v < +mn; r.rangeOverflow = mx !== null && mx !== "" && +v > +mx; }
      }
      const mn = parseInt(el.getAttribute("minlength"));
      if (v && mn > 0) r.tooShort = v.length < mn;
    }
    r.valid = !OK.some(k => r[k]);
    return r;
  };
  const fieldy = {
    get form() { return formOf(this); },
    get labels() { const i = this.id, l = i ? D._all("label").filter(e => e.getAttribute("for") === i) : [], p = this.closest("label"); if (p && !l.includes(p)) l.push(p); return still(l); },
    get validity() { return faults(this); },
    get validationMessage() { const f = faults(this); return f.valid ? "" : f.customError ? this[KEEP].bad : f.valueMissing ? "Please fill in this field." : "Please check this field."; },
    get willValidate() { return !this.disabled; },
    setCustomValidity(s) { kept(this, "x", () => 1); this[KEEP].bad = String(s); },
    checkValidity() { const ok = faults(this).valid; if (!ok) fire(this, "invalid", { cancelable: true }); return ok; },
    reportValidity() { const ok = this.checkValidity(); if (!ok) this.focus(); return ok; }
  };
  const caret = {
    select() { fire(this, "select", { bubbles: true }); }, setSelectionRange(a, b) { kept(this, "x", () => 1); this[KEEP].sel = [a, b]; },
    get selectionStart() { return this[KEEP] && this[KEEP].sel ? this[KEEP].sel[0] : this.value.length; }, set selectionStart(v) { this.setSelectionRange(v, Math.max(v, this.selectionEnd)); },
    get selectionEnd() { return this[KEEP] && this[KEEP].sel ? this[KEEP].sel[1] : this.value.length; }, set selectionEnd(v) { this.setSelectionRange(Math.min(v, this.selectionStart), v); },
    setRangeText(t) { const a = this.selectionStart, b = this.selectionEnd; this.value = this.value.slice(0, a) + t + this.value.slice(b); }
  };
  const TYPES = /^(button|checkbox|color|date|datetime-local|email|file|hidden|image|month|number|password|radio|range|reset|search|submit|tel|text|time|url|week)$/;
  kind("HTMLInputElement", "input", "name placeholder ?disabled ?readOnly ?required ?multiple accept autocomplete pattern min max step alt @src formAction formMethod ?autofocus size defaultValue=value ?defaultChecked=checked width height", fieldy);
  give(P.input, caret);
  give(P.input, {
    get type() { const t = (this.getAttribute("type") || "text").toLowerCase(); return TYPES.test(t) ? t : "text"; }, set type(v) { this.setAttribute("type", v); },
    get value() { const t = this.type; if (t === "checkbox" || t === "radio") { const v = this.getAttribute("value"); return v === null ? "on" : v; } if (t === "file") return ""; return this._field() || ""; },
    set value(v) { const t = this.type; if (t === "checkbox" || t === "radio" || t === "hidden" || t === "submit" || t === "button" || t === "reset") this.setAttribute("value", v === null ? "" : v); else if (t !== "file") this._setField(v === null ? null : String(v).replace(/[\r\n]/g, "")); },
    get checked() { return this._checked(); }, set checked(v) { check(this, !!v); },
    get valueAsNumber() { return this.value === "" ? NaN : +this.value; }, set valueAsNumber(v) { this.value = isNaN(v) ? "" : String(v); }, get valueAsDate() { const d = new Date(this.value); return isNaN(d) ? null : d; },
    get files() { return this.type === "file" ? [] : null; }, get list() { const l = this.getAttribute("list"); return l ? D.getElementById(l) : null; },
    get maxLength() { const n = parseInt(this.getAttribute("maxlength")); return n >= 0 ? n : -1; }, set maxLength(v) { this.setAttribute("maxlength", v); }, get minLength() { const n = parseInt(this.getAttribute("minlength")); return n >= 0 ? n : -1; },
    get indeterminate() { return !!(this[KEEP] && this[KEEP].half); }, set indeterminate(v) { kept(this, "x", () => 1); this[KEEP].half = !!v; },
    stepUp(n = 1) { this.value = String((+this.value || 0) + n * (+this.step || 1)); }, stepDown(n = 1) { this.stepUp(-n); }, showPicker() {}
  });
  take(P.input, "_field", "_setField", "_checked", "_setChecked");
  const check = (el, on) => { if (on && el.type === "radio" && el.name) for (const e of (el.form || D)._all("input[type=radio]")) if (e !== el && e.name === el.name && e.form === el.form) e._setChecked(false); el._setChecked(on); };
  kind("HTMLTextAreaElement", "textarea", "name placeholder ?disabled ?readOnly ?required #rows #cols wrap autocomplete ?autofocus", fieldy);
  give(P.textarea, caret);
  give(P.textarea, { get type() { return "textarea"; }, get value() { return this._field() || ""; }, set value(v) { this._setField(v === null ? null : String(v)); }, get defaultValue() { return this.textContent; }, set defaultValue(v) { this.textContent = v; }, get textLength() { return this.value.length; }, get maxLength() { const n = parseInt(this.getAttribute("maxlength")); return n >= 0 ? n : -1; }, set maxLength(v) { this.setAttribute("maxlength", v); } });
  take(P.textarea, "_field", "_setField");
  kind("HTMLButtonElement", "button", "name value ?disabled formAction formMethod ?autofocus", fieldy);
  give(P.button, { get type() { const t = (this.getAttribute("type") || "").toLowerCase(); return t === "button" || t === "reset" ? t : "submit"; }, set type(v) { this.setAttribute("type", v); } });
  const optsOf = s => s._all("option");
  kind("HTMLSelectElement", "select", "name ?disabled ?required ?multiple #size autocomplete ?autofocus", fieldy);
  give(P.select, {
    get type() { return this.multiple ? "select-multiple" : "select-one"; },
    get options() { const s = this, l = alive(() => optsOf(s), HTMLCollection); return l; },
    get length() { return optsOf(this).length; }, set length(n) { const o = optsOf(this); while (o.length > n) o.pop().remove(); },
    get selectedIndex() { return optsOf(this).findIndex(o => o._checked()); }, set selectedIndex(i) { optsOf(this).forEach((o, k) => o._setChecked(k === +i)); },
    get selectedOptions() { return Object.setPrototypeOf(optsOf(this).filter(o => o._checked()), HTMLCollection.prototype); },
    get value() { const o = optsOf(this).find(o => o._checked()); return o ? o.value : ""; }, set value(v) { let hit = false; v = String(v); for (const o of optsOf(this)) { const on = !hit && o.value === v; o._setChecked(on); hit = hit || on; } },
    add(o, b) { this.insertBefore(o, typeof b === "number" ? this.options[b] || null : b || null); }, item(i) { return optsOf(this)[i] || null; }, namedItem(n) { return named(optsOf(this), n); },
    remove(i) { if (i === undefined) this.parentNode && this.parentNode.removeChild(this); else { const o = optsOf(this)[i]; if (o) o.remove(); } },
    [Symbol.iterator]() { return optsOf(this)[Symbol.iterator](); }
  });
  kind("HTMLOptionElement", "option", "?disabled ?defaultSelected=selected", {
    get value() { const v = this.getAttribute("value"); return v === null ? this.text : v; }, set value(v) { this.setAttribute("value", v); },
    get text() { return this.textContent.replace(/\s+/g, " ").trim(); }, set text(v) { this.textContent = v; }, get label() { return this.getAttribute("label") || this.text; }, set label(v) { this.setAttribute("label", v); },
    get selected() { return this._checked(); }, set selected(v) { const s = this.closest("select"); if (s && v && !s.multiple) for (const o of optsOf(s)) if (o !== this) o._setChecked(false); this._setChecked(!!v); },
    get index() { const s = this.closest("select"); return s ? optsOf(s).indexOf(this) : 0; }, get form() { const s = this.closest("select"); return s ? s.form : null; }
  });
  take(P.option, "_checked", "_setChecked");
  hid(G, "Option", function Option(t = "", v, d, s) { const o = N.create("option", false); if (t) o.textContent = t; if (v !== undefined) o.value = v; if (d) o.defaultSelected = true; if (s) o.selected = true; return o; });
  kind("HTMLOptGroupElement", "optgroup", "?disabled label"); kind("HTMLDataListElement", "datalist", "", { get options() { return byTag(this, "option"); } });
  kind("HTMLLabelElement", "label", "htmlFor=for", { get control() { const f = this.getAttribute("for"); return f !== null ? D.getElementById(f) : this.querySelector("input:not([type=hidden]),select,textarea,button"); }, get form() { const c = this.control; return c ? c.form : null; } });
  kind("HTMLFieldSetElement", "fieldset", "name ?disabled", fieldy); give(P.fieldset, { get elements() { return alive(() => this._all(FIELDS), HTMLCollection); }, get type() { return "fieldset"; } });
  kind("HTMLLegendElement", "legend"); kind("HTMLOutputElement", "output", "name", { get value() { return this.textContent; }, set value(v) { this.textContent = v; } });
  kind("HTMLFormElement", "form", "name target acceptCharset=accept-charset autocomplete ?noValidate", {
    get action() { const a = this.getAttribute("action"); return a ? full(a) : writeURL(here); }, set action(v) { this.setAttribute("action", v); },
    get method() { const m = (this.getAttribute("method") || "get").toLowerCase(); return m === "post" || m === "dialog" ? m : "get"; }, set method(v) { this.setAttribute("method", v); },
    get enctype() { const e = (this.getAttribute("enctype") || "").toLowerCase(); return e === "multipart/form-data" || e === "text/plain" ? e : "application/x-www-form-urlencoded"; }, set enctype(v) { this.setAttribute("enctype", v); }, get encoding() { return this.enctype; },
    get elements() { return alive(() => fieldsOf(this), HTMLCollection); }, get length() { return fieldsOf(this).length; },
    submit() { sendForm(this, null); }, requestSubmit(b = null) { askForm(this, b); },
    reset() { if (!fire(this, "reset", { bubbles: true, cancelable: true })) return; for (const e of fieldsOf(this)) if (e.tagName === "SELECT") optsOf(e).forEach(o => o._setChecked(undefined)); else if (e.type === "checkbox" || e.type === "radio") e._setChecked(undefined); else if (e.tagName === "INPUT" || e.tagName === "TEXTAREA") e._setField(undefined); },
    checkValidity() { let ok = true; for (const e of fieldsOf(this)) if (e.checkValidity && !e.checkValidity()) ok = false; return ok; },
    reportValidity() { for (const e of fieldsOf(this)) if (e.checkValidity && !e.checkValidity()) { e.focus(); return false; } return true; },
    [Symbol.iterator]() { return fieldsOf(this)[Symbol.iterator](); }
  });
  const formProto = P.form, formNames = new Proxy(HTMLElement.prototype, {     // form.user: its field called "user"
    get(t, k, self) { if (Reflect.has(t, k) || typeof k !== "string" || !self || self === formProto || !(self instanceof Node)) return Reflect.get(t, k, self); const l = fieldsOf(self).filter(e => e.getAttribute("name") === k || e.getAttribute("id") === k); return l.length > 1 ? still(l) : l[0]; }
  });
  Object.setPrototypeOf(formProto, formNames);
  const entries = (f, by) => {
    const l = [];
    for (const e of fieldsOf(f)) {
      const n = e.getAttribute("name"), t = e.type;
      if (!n || e.disabled || e.closest("fieldset[disabled]") || (/^(button|submit|reset|image)$/.test(t) && e !== by) || ((t === "checkbox" || t === "radio") && !e.checked) || e.tagName === "FIELDSET" || e.tagName === "OUTPUT" || e.tagName === "OBJECT") continue;
      if (e.tagName === "SELECT") { for (const o of optsOf(e)) if (o._checked() && !o.disabled) l.push([n, o.value]); }
      else l.push([n, t === "file" ? "" : e.value]);
    }
    return l;
  };
  class FormData {
    constructor(f, by) { hid(this, "_l", f ? entries(f, by) : []); }
    append(k, v) { this._l.push([String(k), v instanceof Blob ? v : String(v)]); }
    set(k, v) { k = String(k); v = v instanceof Blob ? v : String(v); const i = this._l.findIndex(p => p[0] === k); if (i < 0) this._l.push([k, v]); else { this._l = this._l.filter((p, j) => j <= i || p[0] !== k); this._l[i] = [k, v]; } }
    delete(k) { k = String(k); this._l = this._l.filter(p => p[0] !== k); }
  }
  pairs(FormData); klass(FormData);
  const multi = l => {
    const b = "----NavigatorForm" + Math.random().toString(36).slice(2) + Math.random().toString(36).slice(2), q = s => s.replace(/\r?\n/g, "%0D%0A").replace(/"/g, "%22");
    let s = "";
    for (const [k, v] of l) s += "--" + b + "\r\nContent-Disposition: form-data; name=\"" + q(k) + "\"" + (v instanceof Blob ? "; filename=\"" + q(v.name || "blob") + "\"\r\nContent-Type: " + (v.type || "application/octet-stream") + "\r\n\r\n" + N.bytesText(v._b) : "\r\n\r\n" + v.replace(/\r?\n/g, "\r\n")) + "\r\n";
    return [s + "--" + b + "--\r\n", "multipart/form-data; boundary=" + b];
  };
  const sendForm = (f, by) => {
    const act = by && by.getAttribute("formaction"), how = by && by.getAttribute("formmethod"), m = how ? how.toLowerCase() : f.method, u = new URL(act ? full(act) : f.action), l = entries(f, by);
    if (m === "dialog") { const d = f.closest("dialog"); if (d) d.close(by ? by.value : undefined); return; }
    if (u.protocol === "javascript:") return;
    const q = new URLSearchParams(l).toString();
    if (m === "get") { u.search = q; leave(u.href, 0); return; }
    const [b, t] = f.enctype === "multipart/form-data" ? multi(l) : [q, "application/x-www-form-urlencoded"];
    N.go(0, u.href, b, t);
  };
  const askForm = (f, by) => {
    if (!f.noValidate && !(by && by.hasAttribute("formnovalidate")) && !f.reportValidity()) { later(() => G.alert("Please look at the form again: a field needs filling in, or isn't right.")); return; }
    if (fire(f, "submit", { bubbles: true, cancelable: true, submitter: by }, SubmitEvent)) sendForm(f, by);
  };
  // what a click does by itself, when a script made it or the browser can't know: true if something
  // a click on a box to tick: it changes first, and back again if a script says no
  const ticks = (el, go) => {
    const c = el.closest("input"), t = c && !c.disabled ? c.type : "";
    if (t !== "checkbox" && t !== "radio") return go();
    const was = c.checked, prev = t === "radio" && c.name ? Array.from((c.form || D).querySelectorAll("input[type=radio]")).find(e => e.name === c.name && e.form === c.form && e.checked) : null;
    check(c, t === "radio" || !was);
    const ok = go();
    if (!ok) { if (prev) check(prev, true); else c._setChecked(was); }
    else if (c.checked !== was) { fire(c, "input", { bubbles: true, composed: true }); fire(c, "change", { bubbles: true }); }
    return ok;
  };
  const acts = el => {
    const c = el.closest("a[href],button,input,label,summary,option");
    if (!c || c.disabled) return false;
    if (c.tagName === "A") { const h = c.getAttribute("href"); follow(h, c.target); return true; }
    if (c.tagName === "SUMMARY") { const d = c.parentElement; if (d && d.tagName === "DETAILS") { d.open = !d.open; later(() => fire(d, "toggle")); return true; } return false; }
    if (c.tagName === "LABEL") { const t = c.control; if (t && t !== el && !t.contains(el)) { if (/^(checkbox|radio|submit|button)$/.test(t.type) || t.tagName === "BUTTON") t.click(); else t.focus(); return true; } return false; }
    const t = c.type;
    if (t === "checkbox" || t === "radio") return true;       // (ticks has done it)
    const f = c.form;
    if ((t === "submit" || t === "image") && f) { askForm(f, c); return true; }
    if (t === "reset" && f) { f.reset(); return true; }
    return false;
  };

  // ---- the document ----
  let ready = "loading", active = null, running = null, writing = null;
  const title = () => D.querySelector("title");
  class Document extends Node {
    constructor() { return Object.setPrototypeOf(N.frag(true), new.target.prototype); }
    get documentElement() { return this.firstElementChild; }
    get head() { return this.querySelector("head"); }
    get body() { const h = this.firstElementChild; for (let c = h && h.firstElementChild; c; c = c.nextElementSibling) if (c.tagName === "BODY" || c.tagName === "FRAMESET") return c; return null; }
    set body(b) { const o = this.body; if (o) o.replaceWith(b); else this.documentElement.appendChild(b); }
    get title() { const t = this.querySelector("title"); return t ? t.textContent.replace(/\s+/g, " ").trim() : ""; }
    set title(v) { let t = this.querySelector("title"); if (!t && this.head) this.head.appendChild(t = N.create("title", false)); if (t) t.textContent = v; }
    get readyState() { return this === D ? ready : "complete"; }
    get URL() { return writeURL(here); } get documentURI() { return writeURL(here); }
    get location() { return this === D ? location : null; } set location(v) { location.href = v; }
    get domain() { return here.hostname; } set domain(v) {}
    get referrer() { return ""; } get lastModified() { return new Date().toString(); }
    get characterSet() { return "UTF-8"; } get charset() { return "UTF-8"; } get inputEncoding() { return "UTF-8"; } get contentType() { return "text/html"; } get compatMode() { return "CSS1Compat"; }
    get cookie() { return N.words(0); } set cookie(v) { N.words(1, v); }
    get defaultView() { return this === D ? G : null; }
    get activeElement() { return active && active.isConnected ? active : this.body; }
    hasFocus() { return true; }
    get hidden() { return false; } get visibilityState() { return "visible"; }
    get currentScript() { return running; }
    get scrollingElement() { return this.documentElement; }
    get fullscreenElement() { return null; } get fullscreenEnabled() { return false; }
    get doctype() { return { name: "html", publicId: "", systemId: "", nodeType: 10 }; }
    get implementation() { return { createHTMLDocument(t) { return parsed("<title>" + (t || "") + "</title><body></body>"); }, hasFeature() { return true; } }; }
    get forms() { return byTag(this, "form"); } get images() { return byTag(this, "img"); } get scripts() { return byTag(this, "script"); } get embeds() { return byTag(this, "embed"); }
    get links() { return alive(() => this._all("a[href],area[href]"), HTMLCollection); } get anchors() { return alive(() => this._all("a[name]"), HTMLCollection); }
    get styleSheets() { return this._all("style").map(sheet); } get adoptedStyleSheets() { return []; } set adoptedStyleSheets(v) {}
    get fonts() { return { ready: Promise.resolve(), load() { return Promise.resolve([]); }, check() { return true; }, add() {}, addEventListener() {}, status: "loaded" }; }
    createElement(t, o) { t = String(t); const d = defs.size && defs.get(t.toLowerCase()); return d ? new d.C() : N.create(t, false); }
    createElementNS(ns, t) { t = String(t); return ns === SVG || /MathML/.test(ns || "") ? N.create(t, true) : this.createElement(t.replace(/^.*:/, "")); }
    createTextNode(s) { return N.text(s, false); } createComment(s) { return N.text(s, true); } createDocumentFragment() { return N.frag(false); } createCDATASection(s) { return N.text(s, false); }
    createAttribute(n) { const a = { name: String(n), value: "", nodeType: 2 }; return a; }
    createEvent(k) { const C = { customevent: CustomEvent, mouseevent: MouseEvent, mouseevents: MouseEvent, uievent: UIEvent, uievents: UIEvent, keyboardevent: KeyboardEvent, focusevent: FocusEvent, messageevent: MessageEvent }[String(k).toLowerCase()] || Event; return new C(""); }
    createRange() { return new Range(); } getSelection() { return G.getSelection(); }
    createTreeWalker(r, what, f) { return new TreeWalker(r, what, f); } createNodeIterator(r, what, f) { return new NodeIterator(r, what, f); }
    importNode(n, deep) { return n.cloneNode(deep); } adoptNode(n) { if (n.parentNode) n.remove(); return n; }
    getElementsByTagName(t) { return alive(() => this._tags(t), HTMLCollection); } getElementsByTagNameNS(x, t) { return this.getElementsByTagName(t); }
    getElementsByClassName(c) { return alive(() => this._classes(c), HTMLCollection); } getElementsByName(n) { n = String(n); return alive(() => this._all("[name]").filter(e => e.getAttribute("name") === n), NodeList); }
    elementFromPoint(x, y) { let best = this.body; y += scrolled(); const go = el => { for (const c of el._children) { const b = N.box(c); if (b && x >= b[0] && x < b[0] + b[2] && y >= b[1] && y < b[1] + b[3]) { best = c; go(c); return; } } }; if (best) go(best); return best; }
    elementsFromPoint(x, y) { const l = []; for (let e = this.elementFromPoint(x, y); e; e = e.parentElement) l.push(e); return l; }
    write(...s) { if (writing) writing.push(s.join("")); } writeln(...s) { this.write(...s, "\n"); } open() { return this; } close() {}
    execCommand() { return false; } queryCommandSupported() { return false; } exitFullscreen() { return Promise.resolve(); }
  }
  parentTakes(Document.prototype);
  take(Document.prototype, "getElementById", "_tags", "_classes");
  handlers(Document.prototype, EVS + " readystatechange visibilitychange DOMContentLoaded selectionchange");
  class HTMLDocument extends Document {}
  klass(Document, HTMLDocument);
  P["#document"] = HTMLDocument.prototype;
  let D;
  const docOf = () => D;
  const parsed = h => { const d = N.frag(true), f = N.piece(h, null), html = N.create("html", false), head = N.create("head", false), body = N.create("body", false); d.appendChild(html); html.appendChild(head); html.appendChild(body); let inHead = true; for (const c of f._nodes) { if (c.nodeType === 1 && /^(HTML|HEAD|BODY)$/.test(c.tagName)) { for (const x of c._nodes) { if (x.nodeType === 1 && (x.tagName === "HEAD" || x.tagName === "BODY")) for (const y of x._nodes) (x.tagName === "HEAD" ? head : body).appendChild(y); else body.appendChild(x); } continue; } inHead = inHead && (c.nodeType !== 1 || /^(TITLE|META|LINK|SCRIPT|STYLE|BASE)$/.test(c.tagName)) && (c.nodeType !== 3 || !c.data.trim()); (inHead ? head : body).appendChild(c); } return d; };
  class DOMParser { parseFromString(s, t) { return parsed(String(s)); } }
  class XMLSerializer { serializeToString(n) { return n.nodeType === 9 ? n.documentElement._outer : n._outer; } }
  class TreeWalker {
    constructor(root, what = -1, f = null) { this.root = root; this.whatToShow = what; this.filter = f; this.currentNode = root; }
    _ok(n) { if (!(this.whatToShow >>> 0 & 1 << n.nodeType - 1)) return 3; const f = this.filter; return f ? typeof f === "function" ? f(n) : f.acceptNode(n) : 1; }
    nextNode() { let n = this.currentNode, r = 1; for (;;) { while (r !== 2 && n.firstChild) { n = n.firstChild; r = this._ok(n); if (r === 1) return this.currentNode = n; } while (n && n !== this.root && !n.nextSibling) n = n.parentNode; if (!n || n === this.root) return null; n = n.nextSibling; r = this._ok(n); if (r === 1) return this.currentNode = n; } }
    previousNode() { let n = this.currentNode; while (n !== this.root) { if (n.previousSibling) { n = n.previousSibling; while (n.lastChild) n = n.lastChild; } else n = n.parentNode; if (!n || n === this.root) return null; if (this._ok(n) === 1) return this.currentNode = n; } return null; }
    parentNode() { let n = this.currentNode; while (n && n !== this.root) { n = n.parentNode; if (n && this._ok(n) === 1) return this.currentNode = n; } return null; }
    _in(a, b) { let n = this.currentNode[a]; while (n) { if (this._ok(n) === 1) return this.currentNode = n; n = n[b]; } return null; }
    firstChild() { return this._in("firstChild", "nextSibling"); } lastChild() { return this._in("lastChild", "previousSibling"); } nextSibling() { return this._in("nextSibling", "nextSibling"); } previousSibling() { return this._in("previousSibling", "previousSibling"); }
  }
  class NodeIterator extends TreeWalker { constructor(r, w, f) { super(r, w, f); this._0 = true; } nextNode() { if (this._0) { this._0 = false; if (this._ok(this.root) === 1) return this.root; } return super.nextNode(); } get referenceNode() { return this.currentNode; } detach() {} }
  class Range {
    constructor() { this.startContainer = this.endContainer = D; this.startOffset = this.endOffset = 0; }
    get collapsed() { return this.startContainer === this.endContainer && this.startOffset === this.endOffset; } get commonAncestorContainer() { return this.startContainer; }
    setStart(n, o) { this.startContainer = n; this.startOffset = o; } setEnd(n, o) { this.endContainer = n; this.endOffset = o; } setStartBefore(n) { this.setStart(n.parentNode, n.parentNode._nodes.indexOf(n)); } setEndAfter(n) { this.setEnd(n.parentNode, n.parentNode._nodes.indexOf(n) + 1); }
    setStartAfter(n) { this.setStart(n.parentNode, n.parentNode._nodes.indexOf(n) + 1); } setEndBefore(n) { this.setEnd(n.parentNode, n.parentNode._nodes.indexOf(n)); }
    selectNode(n) { this.setStartBefore(n); this.setEndAfter(n); } selectNodeContents(n) { this.setStart(n, 0); this.setEnd(n, n._nodes.length); } collapse(s) { if (s) this.setEnd(this.startContainer, this.startOffset); else this.setStart(this.endContainer, this.endOffset); }
    _mid() { return this.startContainer === this.endContainer && this.startContainer.nodeType !== 3 ? this.startContainer._nodes.slice(this.startOffset, this.endOffset) : []; }
    deleteContents() { for (const n of this._mid()) n.remove(); this.endOffset = this.startOffset; } extractContents() { const f = N.frag(false); for (const n of this._mid()) f.appendChild(n); this.endOffset = this.startOffset; return f; } cloneContents() { const f = N.frag(false); for (const n of this._mid()) f.appendChild(n.cloneNode(true)); return f; }
    insertNode(n) { const c = this.startContainer; if (c.nodeType === 3) c.parentNode.insertBefore(n, this.startOffset ? c.splitText(this.startOffset) : c); else c.insertBefore(n, c._nodes[this.startOffset] || null); }
    createContextualFragment(h) { return N.piece(h, this.startContainer.nodeType === 1 ? this.startContainer : null, true); }
    cloneRange() { return Object.assign(new Range(), this); } getBoundingClientRect() { const c = this.startContainer; return (c.nodeType === 1 ? c : c.parentElement || D.body).getBoundingClientRect(); } getClientRects() { return [this.getBoundingClientRect()]; } detach() {} toString() { return this.startContainer.nodeType === 3 && this.startContainer === this.endContainer ? this.startContainer.data.slice(this.startOffset, this.endOffset) : this._mid().map(n => n.textContent).join(""); }
  }
  const NodeFilter = { FILTER_ACCEPT: 1, FILTER_REJECT: 2, FILTER_SKIP: 3, SHOW_ALL: 0xffffffff, SHOW_ELEMENT: 1, SHOW_TEXT: 4, SHOW_COMMENT: 128, SHOW_DOCUMENT: 256, SHOW_DOCUMENT_FRAGMENT: 1024 };
  klass(DOMParser, XMLSerializer, TreeWalker, NodeIterator, Range);
  hid(G, "NodeFilter", NodeFilter);

  // ---- watching ----
  const watchers = [];
  let due = false;
  const note = () => { if (due) return; due = true; queueMicrotask(() => { due = false; for (const w of watchers.slice()) if (w._q.length) { const q = w._q; w._q = []; safe(w._f, w, q, w); } }); };
  class MutationObserver {
    constructor(f) { hid(this, "_f", f); hid(this, "_q", []); hid(this, "_t", []); }
    observe(n, o = {}) { const t = Object.assign({}, o); if (t.attributes === undefined && (t.attributeOldValue || t.attributeFilter)) t.attributes = true; if (t.characterData === undefined && t.characterDataOldValue) t.characterData = true; this._t = this._t.filter(x => x[0] !== n); this._t.push([n, t]); if (!watchers.includes(this)) watchers.push(this); N.tell(true); }
    disconnect() { this._t = []; this._q = []; const i = watchers.indexOf(this); if (i >= 0) watchers.splice(i, 1); if (!watchers.length && !defs.size) N.tell(false); }
    takeRecords() { const q = this._q; this._q = []; return q; }
  }
  H.changed = (type, target, a, b, old) => {
    for (const w of watchers) {
      let hit = null;
      for (const [n, o] of w._t) if (o[type] && (n === target || (o.subtree && n.contains(target))) && !(type === "attributes" && o.attributeFilter && !o.attributeFilter.includes(a))) hit = Object.assign(hit || {}, o);
      if (!hit) continue;
      const l = type === "childList";
      w._q.push({ type, target, addedNodes: still(l && a ? a : []), removedNodes: still(l && b ? b : []), previousSibling: l && a && a.length ? a[0].previousSibling : null, nextSibling: l && a && a.length ? a[a.length - 1].nextSibling : null, attributeName: l || type === "characterData" ? null : a, attributeNamespace: null, oldValue: (type === "attributes" && hit.attributeOldValue) || (type === "characterData" && hit.characterDataOldValue) ? old : null });
      note();
    }
    if (!defs.size) return;
    if (type === "childList") { if (b) for (const n of b) if (!n.isConnected) under(n, e => { if (e[UP] && e.disconnectedCallback) safe(e.disconnectedCallback, e); }); if (a && target.isConnected) for (const n of a) upgrade(n); }
    else if (type === "attributes" && target[UP] && target[UP].watch.includes(a) && target.attributeChangedCallback) safe(target.attributeChangedCallback, target, a, old, target.getAttribute(a), null);
  };
  const under = (n, f) => { if (n.nodeType === 1) f(n); if (n._all) for (const e of n._all("*")) f(e); };
  const upgrade = top => under(top, e => {
    const d = defs.get(e.localName);
    if (!d) return;
    if (!e[UP]) {
      hid(e, UP, d); rising = e;
      if (safe(() => { new d.C(); return true; }) !== true) { rising = null; return; }
      rising = null;
      if (e.attributeChangedCallback) for (const k of d.watch) if (e.hasAttribute(k)) safe(e.attributeChangedCallback, e, k, null, e.getAttribute(k), null);
    }
    if (e.isConnected && e.connectedCallback) safe(e.connectedCallback, e);
  });
  const waiting = new Map();
  const customElements = {
    define(n, C, o) { if (defs.has(n)) throw err("NotSupportedError", n + " is defined already"); if (!/^[a-z][^A-Z]*-/.test(n)) throw err("SyntaxError", n + " isn't a name for an element"); defs.set(n, { C, watch: Array.from(C.observedAttributes || []) }); N.tell(true); if (!(o && o.extends)) for (const e of D._all(n)) upgrade1(e, n); if (waiting.has(n)) { waiting.get(n)[0](C); } },
    get(n) { return defs.has(n) ? defs.get(n).C : undefined; },
    whenDefined(n) { if (defs.has(n)) return Promise.resolve(defs.get(n).C); if (!waiting.has(n)) { let y; const p = new Promise(r => { y = r; }); waiting.set(n, [y, p]); } return waiting.get(n)[1]; },
    upgrade(n) { upgrade(n); }
  };
  const upgrade1 = (e) => { const all = e._all; if (e[UP]) return; const d = defs.get(e.localName); hid(e, UP, d); rising = e; if (safe(() => { new d.C(); return true; }) === true) { if (e.attributeChangedCallback) for (const k of d.watch) if (e.hasAttribute(k)) safe(e.attributeChangedCallback, e, k, null, e.getAttribute(k), null); if (e.connectedCallback) safe(e.connectedCallback, e); } rising = null; };
  const sights = [], sizes = [];
  let looked = -1, lookAt = 0, sawScroll = true;
  const margin = s => split(s || "0px").map(x => parseFloat(x) || 0);
  class IntersectionObserver {
    constructor(f, o = {}) { hid(this, "_f", f); hid(this, "_t", new Map()); const m = margin(o && o.rootMargin); hid(this, "_m", [m[0], m.length > 2 ? m[2] : m[0]]); this.root = (o && o.root) || null; this.rootMargin = (o && o.rootMargin) || "0px"; this.thresholds = [].concat((o && o.threshold) || 0); }
    observe(e) { if (!this._t.has(e)) this._t.set(e, null); if (!sights.includes(this)) sights.push(this); sawScroll = true; }
    unobserve(e) { this._t.delete(e); } disconnect() { this._t.clear(); const i = sights.indexOf(this); if (i >= 0) sights.splice(i, 1); } takeRecords() { return []; }
    _look() {
      const v = N.view(true), q = [], at = this._m, T = this.thresholds.length === 1 ? this.thresholds[0] : 0;
      for (const [e, was] of this._t) {
        let b = e.isConnected ? N.box(e) : null, p = e;
        if (!b && e.isConnected) { while (p && !b) { let s = p.previousElementSibling; while (s && !b) { b = N.box(s); s = s.previousElementSibling; } if (b) b = [b[0], b[1] + b[3], 0, 0]; else { p = p.parentElement; if (p) { const u = N.box(p); if (u) b = [u[0], u[1], 0, 0]; } } } }
        const top = v[2] - at[0], bot = v[2] + v[1] + at[1], h = b ? Math.min(b[1] + b[3], bot) - Math.max(b[1], top) : -1, on = b !== null && h >= 0, r = !on ? 0 : b[3] ? Math.min(1, h / b[3]) : 1, yes = on && (T === 0 || r >= Math.min(T, v[1] / Math.max(1, b[3]) * 0.9));
        if (was === yes) continue;
        this._t.set(e, yes);
        const R = b ? new DOMRect(b[0], b[1] - v[2], b[2], b[3]) : new DOMRect();
        q.push({ target: e, isIntersecting: yes, intersectionRatio: yes ? r : 0, boundingClientRect: R, intersectionRect: yes ? R : new DOMRect(), rootBounds: new DOMRect(0, 0, v[0], v[1]), time: now() });
      }
      if (q.length) safe(this._f, this, q, this);
    }
  }
  class ResizeObserver {
    constructor(f) { hid(this, "_f", f); hid(this, "_t", new Map()); }
    observe(e) { this._t.set(e, null); if (!sizes.includes(this)) sizes.push(this); sawScroll = true; } unobserve(e) { this._t.delete(e); } disconnect() { this._t.clear(); const i = sizes.indexOf(this); if (i >= 0) sizes.splice(i, 1); }
    _look() { const q = []; for (const [e, was] of this._t) { const b = boxOf(e), k = b[2] + "x" + b[3]; if (k === was) continue; this._t.set(e, k); const s = [{ inlineSize: b[2], blockSize: b[3] }]; q.push({ target: e, contentRect: new DOMRect(0, 0, b[2], b[3]), contentBoxSize: s, borderBoxSize: s, devicePixelContentBoxSize: s }); } if (q.length) safe(this._f, this, q, this); }
  }
  class PerformanceObserver { observe() {} disconnect() {} takeRecords() { return []; } }
  hid(PerformanceObserver, "supportedEntryTypes", []);
  klass(MutationObserver, IntersectionObserver, ResizeObserver, PerformanceObserver);
  hid(G, "customElements", customElements);

  // ---- time ----
  let timers = [], nid = 0, frames = [], framed = 0;
  const tasks = [];
  const later = f => { tasks.push(f); };
  const run = (f, a) => { if (typeof f === "function") safe(f, G, ...a); else safe(() => (0, eval)(String(f))); };
  const plan = (f, ms, a, every) => { ms = Math.max(0, Math.min(+ms || 0, 0x7fffffff)); const t = { id: ++nid, due: Date.now() + ms, f, a, every: every ? Math.max(ms, 10) : 0, gone: false }; timers.push(t); return t.id; };
  const drop = id => { const i = timers.findIndex(t => t.id === +id); if (i >= 0) { timers[i].gone = true; timers.splice(i, 1); } };
  let saved = 0;
  H.step = () => {
    const start = Date.now();
    let n = tasks.length;
    while (n-- > 0 && tasks.length) { safe(tasks.shift()); if (Date.now() - start > 200) return 0; }
    let t = Date.now();
    const go = timers.filter(x => x.due <= t).sort((a, b) => a.due - b.due || a.id - b.id);
    for (const x of go) {
      if (x.gone) continue;
      if (x.every) x.due = Math.max(x.due + x.every, Date.now() + 1); else drop(x.id);
      run(x.f, x.a);
      if (Date.now() - start > 200) break;
    }
    t = Date.now();
    if (frames.length && t - framed >= 15) { framed = t; const q = frames; frames = []; for (const x of q) if (!x.gone) safe(x.f, G, now()); }
    if ((sights.length || sizes.length) && t >= lookAt) { const c = N.count(); if (c !== looked || sawScroll) { looked = c; sawScroll = false; lookAt = t + 250; for (const s of sights.slice()) s._look(); for (const s of sizes.slice()) s._look(); } }
    if (dirty && t - saved > 1000) { saved = t; store(); }
    if (tasks.length) return 0;
    let next = frames.length ? Math.max(0, 16 - (Date.now() - framed)) : -1;
    for (const x of timers) { const d = Math.max(0, x.due - Date.now()); if (next < 0 || d < next) next = d; }
    if (((sights.length || sizes.length) && (looked !== N.count() || sawScroll)) || dirty) next = next < 0 ? 250 : Math.min(next, 250);
    return next;
  };

  // ---- asking for things ----
  const asked = new Map();
  const ask = (url, method, head, body, done, script) => { const id = N.ask(url, method, head, body === undefined ? null : body, !!script); asked.set(id, done); return id; };
  const unask = id => { if (asked.delete(id)) N.drop(id); };
  H.reply = (id, status, url, head, body) => { const f = asked.get(id); if (f) { asked.delete(id); safe(f, null, status, url, head, body); } };
  const HNAME = /^[!#$%&'*+\-.^_`|~0-9a-z]+$/i;
  class Headers {
    constructor(h) { hid(this, "_l", []); if (h instanceof Headers) this._l = h._l.map(p => p.slice()); else if (Array.isArray(h)) for (const [k, v] of h) this.append(k, v); else if (h) for (const k of Object.keys(h)) this.append(k, h[k]); }
    append(k, v) { k = String(k); if (!HNAME.test(k)) throw new TypeError("not a header's name: " + k); k = k.toLowerCase(); v = String(v).trim().replace(/[\r\n\0]/g, ""); const p = this._l.find(p => p[0] === k); if (p) p[1] += ", " + v; else this._l.push([k, v]); }
    set(k, v) { this.delete(k); this.append(k, v); } delete(k) { k = String(k).toLowerCase(); this._l = this._l.filter(p => p[0] !== k); }
    getSetCookie() { return []; }
  }
  pairs(Headers);
  give(Headers.prototype, { get(k) { k = String(k).toLowerCase(); const p = this._l.find(p => p[0] === k); return p ? p[1] : null; }, has(k) { return this.get(k) !== null; } });
  const headsOf = t => { const h = new Headers(); for (const l of t.split("\n")) { const i = l.indexOf(":"); if (i > 0 && HNAME.test(l.slice(0, i))) h.append(l.slice(0, i), l.slice(i + 1)); } return h; };
  const FORBID = /^(accept-encoding|connection|content-length|cookie|date|expect|host|keep-alive|origin|referer|te|trailer|transfer-encoding|upgrade|user-agent|via|proxy-.*|sec-.*)$/;
  const headText = h => h._l.filter(p => !FORBID.test(p[0])).map(p => p[0] + ": " + p[1] + "\r\n").join("");
  const join = l => { let n = 0; for (const b of l) n += b.byteLength; const r = new Uint8Array(n); n = 0; for (const b of l) { r.set(new Uint8Array(b.buffer || b, b.byteOffset || 0, b.byteLength), n); n += b.byteLength; } return r.buffer; };
  class Blob {
    constructor(l = [], o = {}) { hid(this, "_b", join(Array.from(l, x => x instanceof Blob ? x._b : x instanceof ArrayBuffer || ArrayBuffer.isView(x) ? x : N.textBytes(String(x))))); hid(this, "_t", String((o && o.type) || "").toLowerCase()); }
    get size() { return this._b.byteLength; } get type() { return this._t; }
    slice(a, b, t) { const r = new Blob([], { type: t }); r._b = this._b.slice(a, b); return r; }
    text() { return Promise.resolve(N.bytesText(this._b)); } arrayBuffer() { return Promise.resolve(this._b.slice(0)); }
  }
  class File extends Blob { constructor(l, n, o) { super(l, o); hid(this, "name", String(n)); hid(this, "lastModified", Date.now()); } }
  class FileReader extends EventTarget {
    constructor() { super(); this.readyState = 0; this.result = null; this.error = null; }
    _do(f) { this.readyState = 1; later(() => { this.readyState = 2; this.result = f(); fire(this, "load", {}, ProgressEvent); fire(this, "loadend", {}, ProgressEvent); }); }
    readAsText(b) { this._do(() => N.bytesText(b._b)); } readAsArrayBuffer(b) { this._do(() => b._b); } readAsDataURL(b) { this._do(() => "data:" + (b.type || "application/octet-stream") + ";base64," + b64(new Uint8Array(b._b))); } abort() {}
  }
  handlers(FileReader.prototype, "load loadend loadstart error abort progress");
  // what a body is sent as: the words or bytes, and their type
  const bodyOf = b => b == null ? [null, null] : typeof b === "string" ? [b, "text/plain;charset=UTF-8"] : b instanceof URLSearchParams ? [b.toString(), "application/x-www-form-urlencoded;charset=UTF-8"] : b instanceof FormData ? multi(b._l) : b instanceof Blob ? [b._b, b.type || null] : b instanceof ArrayBuffer || ArrayBuffer.isView(b) ? [b, null] : b.nodeType ? [b._outer, "text/html;charset=UTF-8"] : [String(b), "text/plain;charset=UTF-8"];
  const readers = {
    get bodyUsed() { return !!this._used; },
    _all() { if (this._used) return Promise.reject(new TypeError("that has been read already")); this._used = true; return Promise.resolve(this._b); },
    text() { return this._all().then(b => typeof b === "string" ? b : b ? N.bytesText(b) : ""); }, json() { return this.text().then(t => JSON.parse(t)); },
    arrayBuffer() { return this._all().then(b => typeof b === "string" ? N.textBytes(b) : b ? ArrayBuffer.isView(b) ? join([b]) : b : new ArrayBuffer(0)); }, blob() { return this.arrayBuffer().then(b => new Blob([b], { type: this.headers.get("content-type") || "" })); },
    formData() { return this.text().then(t => { const f = new FormData(); for (const [k, v] of new URLSearchParams(t)) f.append(k, v); return f; }); }
  };
  class Response {
    constructor(b = null, o = {}) { const [x, t] = bodyOf(b); hid(this, "_b", x); hid(this, "_used", false); this.status = o.status === undefined ? 200 : o.status; this.statusText = o.statusText || ""; this.headers = new Headers(o.headers); if (t && !this.headers.has("content-type")) this.headers.append("content-type", t); this.ok = this.status >= 200 && this.status < 300; this.type = "basic"; this.url = ""; this.redirected = false; }
    clone() { const r = new Response(null, this); r._b = this._b; r.url = this.url; return r; }
    get body() { const me = this; return this._b === null ? null : { getReader() { let done = false; return { read() { if (done) return Promise.resolve({ done: true, value: undefined }); done = true; return me.arrayBuffer().then(b => ({ done: false, value: new Uint8Array(b) })); }, releaseLock() {}, cancel() { return Promise.resolve(); }, closed: Promise.resolve() }; }, cancel() { return Promise.resolve(); } }; }
  }
  give(Response.prototype, readers);
  give(Response, { json(v, o = {}) { const r = new Response(JSON.stringify(v), o); r.headers.set("content-type", "application/json"); return r; }, error() { const r = new Response(null, {}); r.status = 0; r.ok = false; r.type = "error"; return r; }, redirect(u, s = 302) { return new Response(null, { status: s, headers: { location: full(u) } }); } });
  class Request {
    constructor(u, o = {}) { const r = u instanceof Request ? u : null; this.url = r ? r.url : new URL(u, writeURL(baseOf())).href; this.method = (o.method || (r ? r.method : "GET")).toUpperCase(); this.headers = new Headers(o.headers || (r ? r.headers : undefined)); const [x, t] = bodyOf(o.body); hid(this, "_b", o.body == null && r ? r._b : x); hid(this, "_used", false); if (t && !this.headers.has("content-type")) this.headers.append("content-type", t); this.signal = o.signal || (r ? r.signal : new AbortController().signal); this.credentials = o.credentials || "same-origin"; this.mode = o.mode || "cors"; this.cache = o.cache || "default"; this.redirect = o.redirect || "follow"; }
    clone() { return new Request(this); }
  }
  give(Request.prototype, readers);
  class AbortSignal extends EventTarget { constructor() { super(); hid(this, "aborted", false); hid(this, "reason", undefined); } throwIfAborted() { if (this.aborted) throw this.reason; } }
  const abortIt = (s, why) => { if (s.aborted) return; s.aborted = true; s.reason = why === undefined ? err("AbortError", "it was called off") : why; fire(s, "abort"); };
  handlers(AbortSignal.prototype, "abort");
  give(AbortSignal, { abort(why) { const s = new AbortSignal(); abortIt(s, why); return s; }, timeout(ms) { const s = new AbortSignal(); plan(() => abortIt(s, err("TimeoutError", "it took too long")), ms, [], false); return s; }, any(l) { const s = new AbortSignal(); for (const x of l) if (x.aborted) abortIt(s, x.reason); else x.addEventListener("abort", () => abortIt(s, x.reason)); return s; } });
  class AbortController { constructor() { hid(this, "signal", new AbortSignal()); } abort(why) { abortIt(this.signal, why); } }
  klass(Headers, Blob, File, FileReader, Response, Request, AbortSignal, AbortController);
  const dataURL = u => { const m = /^data:([^,]*?)(;base64)?,(.*)$/s.exec(u); if (!m) return null; const raw = unescape2(m[3]); return [m[1] || "text/plain", m[2] ? bin(G.atob(raw)) : N.textBytes(raw)]; };
  const unescape2 = s => { try { return decodeURIComponent(s); } catch { return s; } };
  const bin = s => { const a = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) a[i] = s.charCodeAt(i); return a.buffer; };
  const fetch = (u, o) => new Promise((yes, no) => {
    const r = new Request(u, o || {}), s = r.signal;
    if (s && s.aborted) { no(s.reason); return; }
    const d = r.url.startsWith("data:") ? dataURL(r.url) : null;
    if (d) { const a = new Response(d[1], { headers: { "content-type": d[0] } }); a.url = r.url; yes(a); return; }
    const id = ask(r.url, r.method, headText(r.headers), r._b, (status, url, head, body) => {
      if (!status) { no(new TypeError("Failed to fetch")); return; }
      const a = new Response(null, { status, headers: headsOf(head) });
      a._b = body; a.url = url; a.redirected = url !== r.url;
      const m = /^HTTP\/\S+ \d+ ?(.*)/.exec(head); if (m) a.statusText = m[1].trim();
      yes(a);
    });
    if (s) s.addEventListener("abort", () => { unask(id); no(s.reason); });
  });
  class XMLHttpRequestUpload extends EventTarget {}
  handlers(XMLHttpRequestUpload.prototype, "load loadstart loadend progress error abort timeout");
  class XMLHttpRequest extends EventTarget {
    constructor() { super(); hid(this, "_", { id: 0, heads: new Headers(), got: new Headers(), body: null, type: "", mime: "" }); this.timeout = 0; this.withCredentials = false; hid(this, "readyState", 0); hid(this, "status", 0); hid(this, "statusText", ""); hid(this, "responseURL", ""); hid(this, "upload", new XMLHttpRequestUpload()); this.responseType = ""; }
    open(m, u, later = true) { this.abort(); const x = this._; x.method = String(m).toUpperCase(); x.url = new URL(u, writeURL(baseOf())).href; x.heads = new Headers(); x.sync = !later; x.body = null; this.status = 0; this._to(1); }
    _to(n) { this.readyState = n; fire(this, "readystatechange"); }
    setRequestHeader(k, v) { this._.heads.append(k, v); }
    overrideMimeType(t) { this._.mime = t; }
    send(b) {
      const x = this._, [body, type] = bodyOf(b);
      if (this.readyState !== 1) throw err("InvalidStateError", "open it first");
      if (x.sync) throw err("NetworkError", "a page can't stand still for an answer here");
      if (type && body !== null && !x.heads.has("content-type")) x.heads.append("content-type", type);
      x.id = ask(x.url, x.method, headText(x.heads), x.method === "GET" || x.method === "HEAD" ? null : body, (status, url, head, got) => {
        x.id = 0;
        if (x.timer) drop(x.timer);
        if (!status) { this._end("error"); return; }
        this.status = status; this.responseURL = url; x.got = headsOf(head); x.body = got;
        const m = /^HTTP\/\S+ \d+ ?(.*)/.exec(head); this.statusText = m ? m[1].trim() : "";
        this._to(2); this._to(3);
        this.readyState = 4; fire(this, "readystatechange");
        const o = { loaded: got.byteLength, total: got.byteLength, lengthComputable: true };
        fire(this, "progress", o, ProgressEvent); fire(this, "load", o, ProgressEvent); fire(this, "loadend", o, ProgressEvent);
      });
      fire(this, "loadstart", {}, ProgressEvent);
      if (this.timeout > 0) x.timer = plan(() => { if (x.id) { unask(x.id); x.id = 0; this._end("timeout"); } }, this.timeout, [], false);
    }
    _end(how) { this.status = 0; this._.body = null; this.readyState = 4; fire(this, "readystatechange"); fire(this, how, {}, ProgressEvent); fire(this, "loadend", {}, ProgressEvent); }
    abort() { const x = this._; if (x.id) { unask(x.id); x.id = 0; this._end("abort"); hid(this, "readyState", 0); } }
    getResponseHeader(k) { return this._.got.get(k); }
    getAllResponseHeaders() { return this._.got._l.map(p => p[0] + ": " + p[1] + "\r\n").join(""); }
    get responseText() { return this._.body ? N.bytesText(this._.body) : ""; }
    get responseXML() { return this._.body && /xml|html/.test(this._.got.get("content-type") || "") ? parsed(this.responseText) : null; }
    get response() {
      const x = this._, t = this.responseType;
      if (t === "" || t === "text") return this.responseText;
      if (this.readyState !== 4 || !x.body) return null;
      if (t === "json") { try { return JSON.parse(this.responseText); } catch { return null; } }
      return t === "arraybuffer" ? x.body : t === "blob" ? new Blob([x.body], { type: x.got.get("content-type") || "" }) : t === "document" ? parsed(this.responseText) : null;
    }
  }
  const STATES = { UNSENT: 0, OPENED: 1, HEADERS_RECEIVED: 2, LOADING: 3, DONE: 4 };
  give(XMLHttpRequest, STATES); give(XMLHttpRequest.prototype, STATES);
  handlers(XMLHttpRequest.prototype, "readystatechange load loadstart loadend progress error abort timeout");
  klass(XMLHttpRequestUpload, XMLHttpRequest);

  // ---- bytes and letters ----
  const B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const b64 = a => { const r = []; for (let i = 0; i < a.length; i += 3) { const v = a[i] << 16 | (a[i + 1] || 0) << 8 | (a[i + 2] || 0); r.push(B64[v >> 18] + B64[v >> 12 & 63] + (i + 1 < a.length ? B64[v >> 6 & 63] : "=") + (i + 2 < a.length ? B64[v & 63] : "=")); } return r.join(""); };
  class TextEncoder { get encoding() { return "utf-8"; } encode(s = "") { return new Uint8Array(N.textBytes(String(s))); } encodeInto(s, a) { const b = this.encode(s), n = Math.min(b.length, a.length); a.set(b.subarray(0, n)); return { read: s.length, written: n }; } }
  class TextDecoder { constructor(l = "utf-8") { hid(this, "encoding", String(l).toLowerCase()); } decode(b) { if (b === undefined) return ""; if (/^(iso-8859-1|latin1|windows-1252|ascii)/.test(this.encoding)) { b = new Uint8Array(b.buffer || b, b.byteOffset || 0, b.byteLength); let s = ""; for (let i = 0; i < b.length; i++) s += String.fromCharCode(b[i]); return s; } return N.bytesText(b); } }
  klass(TextEncoder, TextDecoder);

  // ---- what is kept ----
  let dirty = false;
  const stores = {};
  const storage = which => {
    let data = null;
    const d = () => { if (!data) { data = Object.create(null); try { Object.assign(data, JSON.parse(N.words(2, which) || "{}")); } catch {} } return data; };
    const put = (k, v) => { d(); let n = v.length; for (const x in data) n += data[x].length + x.length; if (n > 60000) throw err("QuotaExceededError", "there is no more room for this page's words"); data[k] = v; dirty = dirty || {}; dirty[which] = true; };
    stores[which] = () => JSON.stringify(d());
    const m = give(Object.create(Storage.prototype), {
      getItem(k) { k = String(k); return k in d() ? data[k] : null; }, setItem(k, v) { put(String(k), String(v)); }, removeItem(k) { if (String(k) in d()) { delete data[String(k)]; dirty = dirty || {}; dirty[which] = true; } },
      clear() { data = Object.create(null); dirty = dirty || {}; dirty[which] = true; }, key(i) { return Object.keys(d())[i] || null; }, get length() { return Object.keys(d()).length; }
    });
    return new Proxy(m, { get(t, k) { return typeof k !== "string" || k in t ? Reflect.get(t, k) : d()[k]; }, set(t, k, v) { put(String(k), String(v)); return true; }, has(t, k) { return k in t || k in d(); }, deleteProperty(t, k) { t.removeItem(k); return true; }, ownKeys() { return Object.keys(d()); }, getOwnPropertyDescriptor(t, k) { return k in d() ? { value: data[k], writable: true, enumerable: true, configurable: true } : undefined; } });
  };
  class Storage {}
  klass(Storage);
  const store = () => { const w = dirty; dirty = false; for (const k in w) N.words(3, k + stores[k]()); };

  // ---- where we are ----
  const leave = (u, how) => {
    const n = readURL(u, null), was = writeURL(here);
    if (n && how < 2 && n.hash !== here.hash && writeURL({ ...n, hash: "" }) === writeURL({ ...here, hash: "" })) { here = n; N.address(writeURL(n), how === 0); later(() => { fire(G, "popstate", { state: null }, PopStateEvent); fire(G, "hashchange", { oldURL: was, newURL: writeURL(n) }, HashChangeEvent); }); return; }
    N.go(how, u);
  };
  const follow = (h, target) => {
    const s = String(h).trim();
    if (/^javascript:/i.test(s)) { later(() => { safe(() => (0, eval)(unescape2(s.slice(11)))); }); return; }
    leave(full(s), 0);
  };
  const location = {};
  for (const k of ["href", "protocol", "host", "hostname", "port", "pathname", "search", "hash"]) def(location, k, { get() { return new URL(writeURL(here))[k]; }, set(v) { if (k === "href") { follow(v); return; } const u = new URL(writeURL(here)); u[k] = v; leave(u.href, 0); }, enumerable: true });
  give(location, { get origin() { return new URL(writeURL(here)).origin; }, assign(u) { follow(u); }, replace(u) { leave(full(u), 1); }, reload() { N.go(2, writeURL(here)); }, toString() { return writeURL(here); }, get ancestorOrigins() { return []; }, [Symbol.toStringTag]: "Location" });
  const states = new Map();
  let state = null;
  const to = push => (s, t, u) => { s = s === undefined ? null : structuredClone(s); if (u != null) { const n = readURL(u, baseOf()); if (!n || n.protocol !== here.protocol || hostOf(n) !== hostOf(here)) throw err("SecurityError", "that address is another site's"); if (push) states.set(writeURL(here), state); here = n; } state = s; states.set(writeURL(here), s); N.address(writeURL(here), push); };
  const history = give({}, { get length() { return states.size + 1; }, get state() { return state; }, scrollRestoration: "auto", pushState: to(true), replaceState: to(false), go(n = 0) { N.go(n ? 3 : 2, n ? String(n) : writeURL(here)); }, back() { N.go(3, "-1"); }, forward() { N.go(3, "1"); } });
  H.moved = (u, i) => { const was = writeURL(here); here = readURL(u, null) || here; state = states.has(writeURL(here)) ? states.get(writeURL(here)) : null; fire(G, "popstate", { state }, PopStateEvent); if (readURL(was, null).hash !== here.hash) fire(G, "hashchange", { oldURL: was, newURL: writeURL(here) }, HashChangeEvent); };
  H.hash = u => { const was = writeURL(here); here = readURL(u, null) || here; fire(G, "popstate", { state: null }, PopStateEvent); fire(G, "hashchange", { oldURL: was, newURL: writeURL(here) }, HashChangeEvent); };

  // ---- the window ----
  const media = q => {
    const v = N.view(false), em = (n, u) => parseFloat(n) * (/em/.test(u) ? 16 : 1);
    const one = c => {
      c = c.trim().replace(/^\(|\)$/g, "").trim().toLowerCase();
      if (c === "screen" || c === "all" || c === "only screen" || c === "") return true;
      let m = /^(min|max)-(?:device-)?(width|height)\s*:\s*([\d.]+)(\w*)$/.exec(c);
      if (m) { const x = m[2] === "width" ? v[0] : v[1], y = em(m[3], m[4]); return m[1] === "min" ? x >= y : x <= y; }
      m = /^(width|height)\s*(<=|>=|<|>)\s*([\d.]+)(\w*)$/.exec(c);
      if (m) { const x = m[1] === "width" ? v[0] : v[1], y = em(m[3], m[4]); return m[2] === "<=" ? x <= y : m[2] === ">=" ? x >= y : m[2] === "<" ? x < y : x > y; }
      return c === "orientation: landscape" || c === "orientation:landscape" ? v[0] >= v[1] : /^(any-)?(hover:\s*hover|pointer:\s*fine)$/.test(c) || /^prefers-color-scheme:\s*light$/.test(c) || /^prefers-reduced-motion(:\s*reduce)?$/.test(c);
    };
    return String(q).split(",").some(l => { const not = /^\s*not\s/.test(l), r = l.replace(/^\s*(not|only)\s/, "").split(/\sand\s/i).every(one); return not ? !r : r; });
  };
  class MediaQueryList extends EventTarget { constructor(q) { super(); hid(this, "media", q); hid(this, "_was", media(q)); } get matches() { return media(this.media); } addListener(f) { this.addEventListener("change", f); } removeListener(f) { this.removeEventListener("change", f); } }
  handlers(MediaQueryList.prototype, "change");
  const asks = [];
  const INL = /^(A|ABBR|B|BDI|BDO|BR|CITE|CODE|EM|FONT|I|IMG|KBD|LABEL|MARK|Q|S|SAMP|SMALL|SPAN|STRONG|SUB|SUP|TIME|TT|U|VAR|WBR)$/, INB = /^(BUTTON|INPUT|SELECT|TEXTAREA)$/;
  const USUAL = { position: "static", visibility: "visible", opacity: "1", float: "none", color: "rgb(0, 0, 0)", "background-color": "rgba(0, 0, 0, 0)", "background-image": "none", "font-size": "16px", "font-weight": "400", "font-style": "normal", "font-family": "sans-serif", "line-height": "normal", "text-align": "start", "white-space": "normal", overflow: "visible", "overflow-x": "visible", "overflow-y": "visible", "z-index": "auto", transform: "none", "transition-duration": "0s", "transition-delay": "0s", "animation-name": "none", "animation-duration": "0s", "animation-delay": "0s", "box-sizing": "content-box", direction: "ltr", cursor: "auto", "pointer-events": "auto", content: "normal", clear: "none", "list-style-type": "disc", "max-width": "none", "max-height": "none", "min-width": "0px", "min-height": "0px", top: "auto", left: "auto", right: "auto", bottom: "auto", "flex-direction": "row", "flex-wrap": "nowrap", "vertical-align": "baseline", "text-transform": "none", "text-decoration": "none" };
  const shown = el => { const t = el.tagName; if (/^(HEAD|SCRIPT|STYLE|TEMPLATE|META|LINK|TITLE|NOSCRIPT|BASE)$/.test(t) || el.hasAttribute("hidden")) return "none"; if (el.isConnected && !N.box(el) && el !== D.documentElement && el !== D.body && el.textContent.trim()) return "none"; return t === "LI" ? "list-item" : t === "TABLE" ? "table" : t === "TR" ? "table-row" : t === "TD" || t === "TH" ? "table-cell" : t === "TBODY" ? "table-row-group" : INB.test(t) ? "inline-block" : INL.test(t) ? "inline" : "block"; };
  const getComputedStyle = (el, pseudo) => {
    if (!el || el.nodeType !== 1) throw new TypeError("that isn't an element");
    const get = k => {
      k = k === "cssFloat" ? "float" : kebab(String(k));
      if (/^(webkit|moz|ms)-/.test(k)) k = "-" + k;
      if (pseudo && pseudo !== "") return k === "content" ? "none" : USUAL[k] || "";
      if (k === "width" || k === "height") { const b = boxOf(el); return b[k === "width" ? 2 : 3] + "px"; }
      if (k.startsWith("--")) { for (let e = el; e; e = e.parentElement) { const v = N.styleGet(e.style, k); if (v) return v; } return ""; }
      const v = N.styleGet(el.style, k);
      if (v && v !== "inherit") return v;
      if (k === "display") return shown(el);
      return USUAL[k] !== undefined ? USUAL[k] : /^(margin|padding)|-width$|-radius$/.test(k) ? "0px" : "";
    };
    return new Proxy(Object.create(CSSStyleDeclaration.prototype), { get(t, k) { return k === "getPropertyValue" ? get : k === "getPropertyPriority" ? () => "" : k === "length" ? 0 : k === "cssText" ? "" : typeof k !== "string" ? undefined : k === "item" ? () => "" : get(k); }, has() { return true; } });
  };
  const navigator = give({}, {
    userAgent: N.words(4), appName: "Ninefold Navigator", appVersion: "4.0", appCodeName: "Ninefold", product: "Ninefold", vendor: "", platform: "Ninefold", language: "en-GB", languages: Object.freeze(["en-GB", "en"]), onLine: true, cookieEnabled: true, doNotTrack: "1", hardwareConcurrency: 1, maxTouchPoints: 0, webdriver: false, pdfViewerEnabled: false, plugins: [], mimeTypes: [],
    javaEnabled() { return false; }, sendBeacon() { return true; }, vibrate() { return false; }, clipboard: { writeText() { return Promise.reject(err("NotAllowedError", "a page can't use the Clipboard")); }, readText() { return Promise.reject(err("NotAllowedError", "a page can't use the Clipboard")); } },
    permissions: { query() { return Promise.resolve({ state: "denied", addEventListener() {} }); } }, [Symbol.toStringTag]: "Navigator"
  });
  const performance = give(new EventTarget(), { now, timeOrigin: t0, timing: { navigationStart: t0, fetchStart: t0, domLoading: t0, loadEventEnd: 0 }, navigation: { type: 0, redirectCount: 0 }, mark() { return {}; }, measure() { return {}; }, clearMarks() {}, clearMeasures() {}, getEntries() { return []; }, getEntriesByName() { return []; }, getEntriesByType() { return []; }, toJSON() { return {}; } });
  const crypto = give({}, { getRandomValues(a) { const b = new Uint8Array(a.buffer, a.byteOffset, a.byteLength); for (let i = 0; i < b.length; i++) b[i] = Math.random() * 256; return a; }, randomUUID() { const h = [...crypto.getRandomValues(new Uint8Array(16))]; h[6] = h[6] & 15 | 64; h[8] = h[8] & 63 | 128; return h.map((x, i) => (i === 4 || i === 6 || i === 8 || i === 10 ? "-" : "") + (x + 256).toString(16).slice(1)).join(""); } });
  class MessagePort extends EventTarget { postMessage(d) { const o = this._o; d = structuredClone(d); later(() => fire(o, "message", { data: d }, MessageEvent)); } start() {} close() {} }
  handlers(MessagePort.prototype, "message messageerror");
  class MessageChannel { constructor() { this.port1 = new MessagePort(); this.port2 = new MessagePort(); hid(this.port1, "_o", this.port2); hid(this.port2, "_o", this.port1); } }
  class BroadcastChannel extends EventTarget { constructor(n) { super(); this.name = n; } postMessage() {} close() {} }
  klass(MediaQueryList, MessagePort, MessageChannel, BroadcastChannel);
  const WIN = {
    window: G, self: G, top: G, parent: G, frames: G, opener: null, frameElement: null, name: "", status: "", closed: false, length: 0, origin: new URL(writeURL(here)).origin, isSecureContext: here.protocol === "https:", devicePixelRatio: 1,
    history, navigator, clientInformation: navigator, performance, crypto, fetch, getComputedStyle, screenX: 0, screenY: 0, screenLeft: 0, screenTop: 0,
    get innerWidth() { return N.view(false)[0]; }, get innerHeight() { return N.view(false)[1]; }, get outerWidth() { return N.view(false)[0]; }, get outerHeight() { return N.view(false)[1]; },
    get scrollX() { return 0; }, get pageXOffset() { return 0; }, get scrollY() { return scrolled(); }, get pageYOffset() { return scrolled(); },
    get screen() { const v = N.view(false); return { width: v[5], height: v[6], availWidth: v[5], availHeight: v[6], colorDepth: 24, pixelDepth: 24, orientation: { type: "landscape-primary", angle: 0, addEventListener() {} } }; },
    scrollTo(x, y) { if (x && typeof x === "object") y = x.top; if (y !== undefined) N.scroll(y); }, scroll(x, y) { G.scrollTo(x, y); }, scrollBy(x, y) { if (x && typeof x === "object") y = x.top; N.scroll(scrolled() + (+y || 0)); },
    setTimeout(f, ms, ...a) { return plan(f, ms, a, false); }, setInterval(f, ms, ...a) { return plan(f, ms, a, true); }, clearTimeout: drop, clearInterval: drop, setImmediate(f, ...a) { return plan(f, 0, a, false); }, clearImmediate: drop,
    requestAnimationFrame(f) { const x = { id: ++nid, f, gone: false }; frames.push(x); return x.id; }, cancelAnimationFrame(id) { for (const x of frames) if (x.id === id) x.gone = true; frames = frames.filter(x => !x.gone); },
    requestIdleCallback(f) { return plan(() => f({ didTimeout: false, timeRemaining() { return 20; } }), 1, [], false); }, cancelIdleCallback: drop,
    alert(s = "") { N.dialog(0, String(s)); }, confirm(s = "") { return N.dialog(1, String(s)); }, prompt(s = "", d = "") { return N.dialog(2, String(s), String(d)); }, print() {}, focus() {}, blur() {}, close() {}, stop() {},
    open(u) { if (u) follow(u); return null; }, postMessage(d, o) { d = structuredClone(d); later(() => fire(G, "message", { data: d, origin: G.origin, source: G }, MessageEvent)); },
    matchMedia(q) { const m = new MediaQueryList(String(q)); asks.push(m); if (asks.length > 60) asks.shift(); return m; },
    getSelection() { return { rangeCount: 0, isCollapsed: true, anchorNode: null, focusNode: null, type: "None", toString() { return ""; }, removeAllRanges() {}, addRange() {}, getRangeAt() { return new Range(); }, collapse() {}, empty() {}, selectAllChildren() {} }; },
    atob(s) { s = String(s).replace(/[\s=]/g, ""); let r = "", v = 0, n = 0; if (s.length % 4 === 1) throw err("InvalidCharacterError", "that isn't base64"); for (const c of s) { const i = B64.indexOf(c); if (i < 0) throw err("InvalidCharacterError", "that isn't base64"); v = v << 6 | i; n += 6; if (n >= 8) { n -= 8; r += String.fromCharCode(v >> n & 255); v &= (1 << n) - 1; } } return r; },
    btoa(s) { s = String(s); const a = []; for (let i = 0; i < s.length; i++) { const c = s.charCodeAt(i); if (c > 255) throw err("InvalidCharacterError", "only letters up to 255"); a.push(c); } return b64(a); },
    reportError(e) { say(e); }, CSS: { escape(s) { return String(s).replace(/^(-?)(\d)/, (m, a, d) => a + "\\3" + d + " ").replace(/[^\w\- \\\u0080-\uffff]/g, "\\$&"); }, supports() { return false; } },
    scrollbars: { visible: true }, locationbar: { visible: true }, menubar: { visible: true }, toolbar: { visible: true }, external: {}, visualViewport: give(new EventTarget(), { get width() { return G.innerWidth; }, get height() { return G.innerHeight; }, scale: 1, offsetTop: 0, offsetLeft: 0 })
  };
  // a page's script may put its own in the place of any of these
  for (const k of Object.keys(WIN)) { const d = own(WIN, k); d.enumerable = false; d.configurable = true; if (d.get) { if (!d.set) d.set = function (v) { def(G, k, { value: v, writable: true, configurable: true, enumerable: true }); }; } else d.writable = true; def(G, k, d); }
  def(G, "location", { get() { return location; }, set(v) { location.href = v; }, configurable: false, enumerable: true });
  for (const k of ["addEventListener", "removeEventListener", "dispatchEvent"]) { const f = EventTarget.prototype[k]; hid(G, k, { [k](...a) { return f.apply(this == null ? G : this, a); } }[k]); }
  handlers(G, EVS + " beforeunload unload hashchange popstate message messageerror resize pageshow pagehide storage online offline DOMContentLoaded unhandledrejection rejectionhandled languagechange orientationchange");
  for (const k of ["localStorage", "sessionStorage"]) { let s = null; def(G, k, { get() { return s || (s = storage(k[0])); }, configurable: true, enumerable: false }); }
  hid(G, "Window", class Window extends EventTarget {});
  def(G.Window, Symbol.hasInstance, { value: x => x === G });
  H.sized = () => { sawScroll = true; fire(G, "resize"); for (const m of asks.slice()) { const on = m.matches; if (on !== m._was) { m._was = on; const e = new Event("change"); hid(e, "matches", on); hid(e, "media", m.media); send(m, e, true); } } };
  H.scrolled = () => { sawScroll = true; fire(D, "scroll", { bubbles: true }); };

  // ---- the page's own scripts ----
  H.loading = true;
  const line = [], lateq = [];            // those that run in their order; those after the page
  let open = 0, old = false, begun = false;
  const isJS = t => t === null || t === "" || /^(text|application)\/(x-)?(java|ecma)script(1\.\d)?$/i.test(t.trim()) || /^(text\/)?(live|j)script$/i.test(t.trim());
  const exec = (s, src, name) => {
    const was = running, w = writing;
    running = s.tagName ? s : null;
    writing = begun ? null : [];
    const wrote = () => writing;
    N.run(src, name);
    const out = wrote();
    running = was; writing = w;
    if (out && out.length && s.parentNode) s.parentNode.insertBefore(N.piece(out.join(""), s.parentNode, true), s.nextSibling);
  };
  const turn = () => {                     // whatever can run now
    while (line.length && line[0].src !== undefined) { const x = line.shift(); if (x.src !== null) exec(x.s, x.src, x.name); if (x.ev) fire(x.s, x.src === null ? "error" : "load"); }
    if (line.length || begun) { done(); return; }
    if (ready === "loading") { ready = "interactive"; fire(D, "readystatechange"); }
    while (lateq.length && lateq[0].src !== undefined) { const x = lateq.shift(); if (x.src !== null) exec(x.s, x.src, x.name); if (x.ev) fire(x.s, x.src === null ? "error" : "load"); if (line.length) { turn(); return; } }
    if (lateq.length) return;
    begun = true;
    fire(D, "DOMContentLoaded", { bubbles: true });
    done();
  };
  let over = false;
  const done = () => { if (!begun || open || line.length || over) return; over = true; later(() => { ready = "complete"; fire(D, "readystatechange"); fire(G, "load"); fire(G, "pageshow", { persisted: false }, PageTransitionEvent); H.loading = false; }); };
  const arrives = (s, x, dyn) => {
    const u = full(s.getAttribute("src")), d = u.startsWith("data:") ? dataURL(u) : null;
    x.name = u.replace(/[?#].*$/, "").replace(/^.*\/(?=.)/, ""); x.ev = true; open++;
    const got = src => { open--; x.src = src; if (x.alone) { if (src !== null) exec(s, src, x.name); fire(s, src === null ? "error" : "load"); done(); } else turn(); };
    if (d) { later(() => got(N.bytesText(d[1]))); return; }
    ask(u, "GET", "", null, (status, url, head, body) => got(status >= 200 && status < 300 ? N.bytesText(body) : null), true);
  };
  H.fresh = () => {
    for (const s of N.fresh()) {
      const t = s.getAttribute("type"), mod = t !== null && t.trim().toLowerCase() === "module", src = s.getAttribute("src");
      if (!(mod ? !old : isJS(t) && (old || !s.hasAttribute("nomodule")))) continue;
      const x = { s, src: undefined, name: "page", ev: false, alone: false };
      if (begun || running) {
        if (src === null) { exec(s, s.textContent, "page"); continue; }
        if (running && writing && !s.hasAttribute("async")) line.unshift(x); else if (s[KEEP] && s[KEEP].async === false) line.push(x); else x.alone = true;
        arrives(s, x);
        continue;
      }
      if (src === null) { x.src = s.textContent; (mod ? lateq : line).push(x); continue; }
      if (s.hasAttribute("async")) x.alone = true; else (mod || s.hasAttribute("defer") ? lateq : line).push(x);
      arrives(s, x);
    }
  };
  H.begin = d => { D = d; hid(G, "document", d); };
  H.start = () => { old = D._all("script[nomodule]").length > 0; H.fresh(); turn(); };

  // ---- the reader ----
  let over_ = null, down = null;
  const mods = m => ({ shiftKey: !!(m & 1), ctrlKey: !!(m & 2), altKey: !!(m & 4), metaKey: !!(m & 8) });
  const focusOn = el => {
    if (el === active) return;
    const was = active;
    active = H.focal = el;
    if (was) { fire(was, "blur", { relatedTarget: el, view: G }, FocusEvent); fire(was, "focusout", { bubbles: true, relatedTarget: el, view: G }, FocusEvent); }
    if (el) { fire(el, "focus", { relatedTarget: was, view: G }, FocusEvent); fire(el, "focusin", { bubbles: true, relatedTarget: was, view: G }, FocusEvent); }
  };
  H.focus = (n, on) => { if (on) focusOn(n); else if (!n || active === n) focusOn(null); };
  H.mouse = (type, n, x, y, m, b) => {
    if (n && n.nodeType !== 1) n = n.parentElement;
    n = n || D.body || D.documentElement;
    if (!n) return false;
    const o = { bubbles: true, cancelable: true, composed: true, view: G, clientX: x, clientY: y, screenX: x, screenY: y, button: b, buttons: type === "mousedown" ? 1 : 0, which: 1, detail: type === "dblclick" ? 2 : 1, ...mods(m) };
    if (type === "mousemove" && n !== over_) {
      const was = over_ && over_.isConnected ? over_ : null, up = e => { const l = []; for (; e && e.nodeType === 1; e = e.parentNode) l.push(e); return l; }, A = up(was), B = up(n);
      over_ = n;
      if (was) { fire(was, "pointerout", { ...o, relatedTarget: n }, PointerEvent); fire(was, "mouseout", { ...o, relatedTarget: n }, MouseEvent); for (const e of A) if (!B.includes(e)) { fire(e, "pointerleave", { ...o, bubbles: false, relatedTarget: n }, PointerEvent); fire(e, "mouseleave", { ...o, bubbles: false, relatedTarget: n }, MouseEvent); } }
      fire(n, "pointerover", { ...o, relatedTarget: was }, PointerEvent); fire(n, "mouseover", { ...o, relatedTarget: was }, MouseEvent);
      for (const e of B.reverse()) if (!A.includes(e)) { fire(e, "pointerenter", { ...o, bubbles: false, relatedTarget: was }, PointerEvent); fire(e, "mouseenter", { ...o, bubbles: false, relatedTarget: was }, MouseEvent); }
    }
    const pt = { mousedown: "pointerdown", mouseup: "pointerup", mousemove: "pointermove" }[type];
    let no = pt ? !fire(n, pt, o, PointerEvent) : false;
    if (n.closest && n.closest("[disabled]") && type !== "mousemove") return true;
    if (type === "click" && /^(checkbox|radio)$/.test(n.type)) { ticks(n, () => fire(n, type, o, PointerEvent)); return true; }
    no = !fire(n, type, o, type === "click" ? PointerEvent : MouseEvent) || no;
    if (type === "click" && !no) { const c = n.closest("a[href],button,input,label,select,textarea,summary"); if (c && (c.tagName === "LABEL" || c.tagName === "SUMMARY" || (c.tagName === "A" && /^\s*javascript:/i.test(c.getAttribute("href"))) || (c.tagName === "BUTTON" && !/^(submit)$/.test(c.type)))) return acts(n); }
    return no;
  };
  const KEYS = { 1: ["Home", 36], 3: ["Enter", 13], 4: ["End", 35], 8: ["Backspace", 8], 9: ["Tab", 9], 11: ["PageUp", 33], 12: ["PageDown", 34], 13: ["Enter", 13], 27: ["Escape", 27], 28: ["ArrowLeft", 37], 29: ["ArrowRight", 39], 30: ["ArrowUp", 38], 31: ["ArrowDown", 40], 127: ["Delete", 46] };
  H.key = (type, n, k, m) => {
    if (n && n.nodeType !== 1) n = n.parentElement;
    n = n || (active && active.isConnected ? active : D.body) || D.documentElement;
    const s = KEYS[k], ch = s ? s[0] : String.fromCharCode(k), up = ch.toUpperCase(), code = s ? s[1] : up.charCodeAt(0);
    const o = { bubbles: true, cancelable: true, composed: true, view: G, key: ch, code: s ? s[0] : /[A-Z]/.test(up) ? "Key" + up : /[0-9]/.test(up) ? "Digit" + up : k === 32 ? "Space" : "", keyCode: code, which: code, ...mods(m) };
    let no = !fire(n, type, o, KeyboardEvent);
    if (type === "keydown" && !no && (!s || k === 13) && !(m & 10)) no = !fire(n, "keypress", { ...o, keyCode: k, charCode: k, which: k }, KeyboardEvent);
    return no;
  };
  H.typed = n => { if (n) { if (n[KEEP]) n[KEEP].sel = null; if (n.type === "radio") check(n, n.checked); fire(n, "input", { bubbles: true, composed: true, view: G, inputType: "insertText" }, InputEvent); } };
  H.settled = n => { fire(n, "change", { bubbles: true }); };
  H.submit = (n, by) => { const f = n && formOf(n); if (!f) return; if (!by) { const b = fieldsOf(f).find(e => (e.tagName === "BUTTON" || e.tagName === "INPUT") && e.type === "submit"); if (b && b.disabled) return; if (b) { b.click(); return; } } askForm(f, by ? n : null); };
})(globalThis);
