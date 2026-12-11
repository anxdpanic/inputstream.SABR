// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 inputstream.sabr
// A minimal browser page for BotGuard, modelled on what BotGuard reads from
// JSDOM (a headless page: nothing is laid out, the page is hidden, no WebGL).
// Plain script: defines installDom and shimTouched on the global object.
// Used by bg.mjs (QuickJS) and node-bg.mjs (Node).
var shimTouched = new Set();

// Bound functions print as "[native code]" in both V8 and QuickJS.
function shimNative(fn) { return fn.bind(null); }

function shimMethods(proto, methods) {
  Object.keys(methods).forEach(function (name) {
    var impl = methods[name];
    var wrapper = function () { return impl.apply(this, arguments); };
    Object.defineProperty(proto, name, { value: wrapper, writable: true, configurable: true, enumerable: true });
  });
}

function shimClass(name, parent) {
  var ctor = function () { throw new TypeError('Illegal constructor'); };
  Object.defineProperty(ctor, 'name', { value: name });
  ctor.prototype = Object.create(parent ? parent.prototype : Object.prototype);
  Object.defineProperty(ctor.prototype, 'constructor', { value: ctor, writable: true, configurable: true });
  Object.defineProperty(ctor.prototype, Symbol.toStringTag, { value: name, configurable: true });
  return ctor;
}

// CSS properties read back as "" until set, as in a browser.
function shimStyle() {
  var CSSStyleDeclaration = shimStyle.ctor || (shimStyle.ctor = shimClass('CSSStyleDeclaration'));
  var values = Object.create(CSSStyleDeclaration.prototype);
  values.cssText = '';
  return new Proxy(values, {
    get: function (t, k) { if (k in t || typeof k === 'symbol') return t[k]; return ''; },
    has: function (t, k) { return typeof k === 'string' ? true : k in t; }
  });
}

// Adds the properties a real page object has (from shim-props.js) that the
// shim does not implement: methods become no-ops, values take their defaults.
function shimFill(obj, table) {
  if (!table) return obj;
  Object.keys(table).forEach(function (key) {
    if (key in obj) return;
    var v = table[key];
    if (v === 'fn') v = /^(get|query|closest|item|lookup)/.test(key) ? function () { return null; } : function () {};
    else if (v === '__undefined') v = undefined;
    else if (v === '__object') v = {};
    try { obj[key] = v; } catch (e) {}
  });
  return obj;
}

// A read-only list view (NodeList, HTMLCollection) over an array.
function shimList(ctor, items) {
  var list = Object.create(ctor.prototype);
  items.forEach(function (item, i) { Object.defineProperty(list, i, { value: item, enumerable: true }); });
  Object.defineProperty(list, 'length', { value: items.length });
  return list;
}

function shimListClass(name) {
  var ctor = shimClass(name);
  shimMethods(ctor.prototype, {
    item: function (i) { return this[i] || null; },
    forEach: function (fn, self) { for (var i = 0; i < this.length; i++) fn.call(self, this[i], i, this); },
    namedItem: function () { return null; }
  });
  ctor.prototype[Symbol.iterator] = Array.prototype[Symbol.iterator];
  return ctor;
}

function shimProps() { return typeof SHIM_PROPS !== 'undefined' ? SHIM_PROPS : null; }

var SHIM_NODE_TYPES = ['ELEMENT_NODE', 'ATTRIBUTE_NODE', 'TEXT_NODE', 'CDATA_SECTION_NODE',
  'ENTITY_REFERENCE_NODE', 'ENTITY_NODE', 'PROCESSING_INSTRUCTION_NODE', 'COMMENT_NODE',
  'DOCUMENT_NODE', 'DOCUMENT_TYPE_NODE', 'DOCUMENT_FRAGMENT_NODE', 'NOTATION_NODE'];

function shimEventTarget(proto) {
  shimMethods(proto, {
    addEventListener: function (type, fn) {
      if (!this.__listeners) Object.defineProperty(this, '__listeners', { value: {} });
      (this.__listeners[type] = this.__listeners[type] || []).push(fn);
    },
    removeEventListener: function (type, fn) {
      var list = this.__listeners && this.__listeners[type];
      if (list) { var i = list.indexOf(fn); if (i >= 0) list.splice(i, 1); }
    },
    dispatchEvent: function (event) {
      var list = (this.__listeners && this.__listeners[event.type]) || [];
      var self = this;
      list.slice().forEach(function (fn) { fn.call(self, event); });
      var handler = this['on' + event.type];
      if (typeof handler === 'function') handler.call(this, event);
      return true;
    }
  });
}

function installDom(g, ytcfg, userAgent) {
  var EventTarget = shimClass('EventTarget');
  shimEventTarget(EventTarget.prototype);
  var Node = shimClass('Node', EventTarget);
  SHIM_NODE_TYPES.forEach(function (n, i) { Node[n] = i + 1; Node.prototype[n] = i + 1; });
  ['DISCONNECTED', 'PRECEDING', 'FOLLOWING', 'CONTAINS', 'CONTAINED_BY', 'IMPLEMENTATION_SPECIFIC']
    .forEach(function (n, i) { Node['DOCUMENT_POSITION_' + n] = 1 << i; Node.prototype['DOCUMENT_POSITION_' + n] = 1 << i; });
  var Element = shimClass('Element', Node);
  var NodeList = shimListClass('NodeList');
  var HTMLCollection = shimListClass('HTMLCollection');
  var HTMLElement = shimClass('HTMLElement', Element);
  var Document = shimClass('Document', Node);
  var HTMLDocument = shimClass('HTMLDocument', Document);
  var Event = shimClass('Event');
  var UIEvent = shimClass('UIEvent', Event);
  var MouseEvent = shimClass('MouseEvent', UIEvent);
  var Location = shimClass('Location');
  var Navigator = shimClass('Navigator');
  var classes = { iframe: 'HTMLIFrameElement', div: 'HTMLDivElement', canvas: 'HTMLCanvasElement',
    img: 'HTMLImageElement', a: 'HTMLAnchorElement', script: 'HTMLScriptElement', span: 'HTMLSpanElement',
    body: 'HTMLBodyElement', head: 'HTMLHeadElement', html: 'HTMLHtmlElement' };
  var ctors = {};
  Object.keys(classes).forEach(function (tag) { ctors[tag] = shimClass(classes[tag], HTMLElement); });

  var document;
  function newEvent(type) {
    var e = Object.create(MouseEvent.prototype);
    Object.assign(e, { type: type || '', bubbles: false, cancelable: false, defaultPrevented: false,
      isTrusted: false, timeStamp: Date.now(), screenX: 0, screenY: 0, clientX: 0, clientY: 0,
      button: 0, buttons: 0, ctrlKey: false, shiftKey: false, altKey: false, metaKey: false,
      detail: 0, view: null, which: 0, relatedTarget: null, pageX: 0, pageY: 0, offsetX: 0, offsetY: 0,
      x: 0, y: 0, movementX: 0, movementY: 0, layerX: 0, layerY: 0, target: null, currentTarget: null,
      srcElement: null, eventPhase: 0, composed: false, returnValue: true, cancelBubble: false });
    return shimFill(e, shimProps() && shimProps().event);
  }
  shimMethods(Event.prototype, {
    initEvent: function (type, bubbles, cancelable) { this.type = type; this.bubbles = !!bubbles; this.cancelable = !!cancelable; },
    preventDefault: function () { this.defaultPrevented = true; },
    stopPropagation: function () {}, stopImmediatePropagation: function () {}
  });
  shimMethods(MouseEvent.prototype, {
    initMouseEvent: function (type, bubbles, cancelable) { this.type = type; this.bubbles = !!bubbles; this.cancelable = !!cancelable; }
  });

  function isAttached(el) {
    for (var n = el; n; n = n.parentNode) if (n === document) return true;
    return false;
  }

  function createElement(tag) {
    var lower = String(tag).toLowerCase();
    shimTouched.add('createElement(' + lower + ')');
    var el = Object.create((ctors[lower] || HTMLElement).prototype);
    Object.assign(el, { tagName: lower.toUpperCase(), nodeName: lower.toUpperCase(), nodeType: 1,
      style: shimStyle(), __kids: [], localName: lower, title: '', lang: '', dir: '', hidden: false,
      tabIndex: -1, draggable: false, spellcheck: true, contentEditable: 'inherit', isContentEditable: false,
      onclick: null, parentNode: null, ownerDocument: document, textContent: '', innerHTML: '',
      id: '', className: '', offsetWidth: 0, offsetHeight: 0, offsetTop: 0, offsetLeft: 0,
      clientWidth: 0, clientHeight: 0, scrollWidth: 0, scrollHeight: 0 });
    Object.defineProperty(el, '__attrs', { value: {} });
    if (lower === 'iframe') {
      el.src = ''; el.srcdoc = '';
      Object.defineProperty(el, 'contentWindow', { get: function () { return isAttached(this) ? g : null; } });
      Object.defineProperty(el, 'contentDocument', { get: function () { return isAttached(this) ? document : null; } });
    }
    if (lower === 'canvas') { el.width = 300; el.height = 150; }
    if (lower === 'a') el.href = '';
    if (lower === 'img') { el.src = ''; el.width = 0; el.height = 0; el.complete = true; el.naturalWidth = 0; el.naturalHeight = 0; }
    var props = shimProps();
    return shimFill(el, props && (props.elements[lower] || props.elements.div));
  }

  shimMethods(Node.prototype, {
    appendChild: function (c) { if (c.parentNode) c.parentNode.removeChild(c); c.parentNode = this; this.__kids.push(c); return c; },
    removeChild: function (c) { var i = this.__kids.indexOf(c); if (i < 0) throw new Error('NotFoundError'); this.__kids.splice(i, 1); c.parentNode = null; return c; },
    insertBefore: function (c, ref) { var i = this.__kids.indexOf(ref); if (c.parentNode) c.parentNode.removeChild(c); c.parentNode = this; if (i < 0) this.__kids.push(c); else this.__kids.splice(i, 0, c); return c; },
    replaceChild: function (c, old) { var i = this.__kids.indexOf(old); if (i < 0) throw new Error('NotFoundError'); this.__kids[i] = c; old.parentNode = null; c.parentNode = this; return old; },
    contains: function (n) { for (; n; n = n.parentNode) if (n === this) return true; return false; },
    hasChildNodes: function () { return this.__kids.length > 0; },
    compareDocumentPosition: function (other) {
      if (other === this) return 0;
      if (this.contains(other)) return 20;
      if (other && other.contains && other.contains(this)) return 10;
      return 37;
    },
    isSameNode: function (other) { return other === this; },
    isEqualNode: function (other) { return other === this; },
    cloneNode: function () { return createElement(this.nodeName.toLowerCase()); },
    getRootNode: function () { var n = this; while (n.parentNode) n = n.parentNode; return n; },
    normalize: function () {},
    lookupNamespaceURI: function () { return 'http://www.w3.org/1999/xhtml'; },
    lookupPrefix: function () { return null; },
    isDefaultNamespace: function (ns) { return ns === 'http://www.w3.org/1999/xhtml'; }
  });
  function nodeGetter(name, get) { Object.defineProperty(Node.prototype, name, { get: get, configurable: true, enumerable: true }); }
  nodeGetter('isConnected', function () { return isAttached(this); });
  nodeGetter('firstChild', function () { return this.__kids[0] || null; });
  nodeGetter('lastChild', function () { return this.__kids[this.__kids.length - 1] || null; });
  nodeGetter('parentElement', function () { return this.parentNode && this.parentNode.nodeType === 1 ? this.parentNode : null; });
  nodeGetter('childNodes', function () { return shimList(NodeList, this.__kids); });
  nodeGetter('children', function () { return shimList(HTMLCollection, this.__kids.filter(function (c) { return c.nodeType === 1; })); });
  nodeGetter('nextSibling', function () { var s = this.parentNode && this.parentNode.__kids; return s ? s[s.indexOf(this) + 1] || null : null; });
  nodeGetter('previousSibling', function () { var s = this.parentNode && this.parentNode.__kids; return s ? s[s.indexOf(this) - 1] || null : null; });
  nodeGetter('childElementCount', function () { return this.children.length; });
  nodeGetter('namespaceURI', function () { return this.nodeType === 1 ? 'http://www.w3.org/1999/xhtml' : null; });
  shimMethods(Element.prototype, {
    setAttribute: function (k, v) { this.__attrs[k] = String(v); },
    getAttribute: function (k) { return k in this.__attrs ? this.__attrs[k] : null; },
    hasAttribute: function (k) { return k in this.__attrs; },
    removeAttribute: function (k) { delete this.__attrs[k]; },
    setAttributeNS: function (ns, k, v) { this.__attrs[k] = String(v); },
    getAttributeNS: function (ns, k) { return k in this.__attrs ? this.__attrs[k] : null; },
    hasAttributeNS: function (ns, k) { return k in this.__attrs; },
    removeAttributeNS: function (ns, k) { delete this.__attrs[k]; },
    getAttributeNode: function () { return null; }, getAttributeNodeNS: function () { return null; },
    hasAttributes: function () { return Object.keys(this.__attrs).length > 0; },
    getAttributeNames: function () { return Object.keys(this.__attrs); },
    matches: function () { return false; }, closest: function () { return null; },
    getClientRects: function () { return []; },
    scrollIntoView: function () {}, attachShadow: function () { throw new Error('NotSupportedError'); },
    insertAdjacentElement: function (pos, el) { return el; }, insertAdjacentHTML: function () {},
    remove: function () { if (this.parentNode) this.parentNode.removeChild(this); },
    append: function () { for (var i = 0; i < arguments.length; i++) this.appendChild(arguments[i]); },
    getBoundingClientRect: function () { return { x: 0, y: 0, width: 0, height: 0, top: 0, left: 0, right: 0, bottom: 0 }; },
    getElementsByTagName: function () { return []; },
    querySelector: function () { return null; }, querySelectorAll: function () { return []; },
    focus: function () {}, blur: function () {},
    click: function () { var e = newEvent('click'); this.dispatchEvent(e); }
  });
  shimMethods(ctors.canvas.prototype, {
    getContext: function () { return null; },
    toDataURL: function () { return 'data:,'; }
  });

  var location = Object.create(Location.prototype);
  Object.assign(location, {
    href: 'https://www.youtube.com/', origin: 'https://www.youtube.com', protocol: 'https:',
    host: 'www.youtube.com', hostname: 'www.youtube.com', port: '', pathname: '/', search: '', hash: ''
  });
  shimMethods(Location.prototype, {
    toString: function () { return this.href; }, assign: function () {}, replace: function () {}, reload: function () {}
  });

  document = Object.create(HTMLDocument.prototype);
  var html = createElement('html');
  var head = createElement('head');
  var body = createElement('body');
  Object.assign(document, { nodeType: 9, nodeName: "#document", __kids: [], parentNode: null,
    location: location, URL: location.href, documentURI: location.href, referrer: '', cookie: '',
    title: '', readyState: 'loading', visibilityState: 'hidden', hidden: true,
    characterSet: 'UTF-8', charset: 'UTF-8', inputEncoding: 'UTF-8', contentType: 'text/html',
    compatMode: 'CSS1Compat', defaultView: g, documentElement: html, head: head, body: body });
  document.appendChild(html); html.appendChild(head); html.appendChild(body);
  shimMethods(Document.prototype, {
    createElement: createElement,
    createElementNS: function (ns, tag) { return createElement(tag); },
    createTextNode: function (t) { var n = createElement('#text'); n.nodeType = 3; n.textContent = t; return n; },
    createEvent: function () { return newEvent(''); },
    getElementById: function () { return null; },
    getElementsByTagName: function (tag) {
      var map = { html: [html], head: [head], body: [body] };
      return map[String(tag).toLowerCase()] || [];
    },
    getElementsByClassName: function () { return []; },
    querySelector: function () { return null; }, querySelectorAll: function () { return []; },
    hasFocus: function () { return false; }
  });

  var navigator = Object.create(Navigator.prototype);
  Object.assign(navigator, {
    userAgent: userAgent, appVersion: userAgent.slice(8), appName: 'Netscape', appCodeName: 'Mozilla',
    platform: '', vendor: 'Apple Computer, Inc.', product: 'Gecko', productSub: '20030107',
    vendorSub: '', language: 'en-US', languages: ['en-US', 'en'], cookieEnabled: true, onLine: true,
    hardwareConcurrency: 4, maxTouchPoints: 0, webdriver: false, plugins: [], mimeTypes: []
  });
  shimMethods(Navigator.prototype, { javaEnabled: function () { return false; } });
  shimFill(navigator, shimProps() && shimProps().navigator);
  shimFill(document, shimProps() && shimProps().document);
  shimFill(location, shimProps() && shimProps().location);

  // Both QuickJS-ng and Node define a read-only navigator getter; replace it.
  Object.defineProperty(g, 'navigator', { value: navigator, writable: true, configurable: true });
  var windowTarget = Object.create(EventTarget.prototype);
  ['addEventListener', 'removeEventListener', 'dispatchEvent'].forEach(function (name) {
    g[name] = EventTarget.prototype[name].bind(windowTarget);
  });
  Object.assign(g, {
    window: g, self: g, top: g, parent: g, frames: g,
    document: document, location: location, origin: location.origin,
    NodeList: NodeList, HTMLCollection: HTMLCollection,     EventTarget: EventTarget, Node: Node, Element: Element, HTMLElement: HTMLElement,
    Document: Document, HTMLDocument: HTMLDocument, Event: Event, MouseEvent: MouseEvent,
    screen: { width: 0, height: 0, availWidth: 0, availHeight: 0, colorDepth: 24, pixelDepth: 24 },
    innerWidth: 1024, innerHeight: 768, outerWidth: 1024, outerHeight: 768, devicePixelRatio: 1,
    yt: { config_: ytcfg }
  });
  Object.keys(ctors).forEach(function (tag) { g[classes[tag]] = ctors[tag]; });
  Object.defineProperty(g, Symbol.toStringTag, { value: 'Window', configurable: true });

  // Finish "loading" the page shortly after, as a browser (and JSDOM) does.
  setTimeout(function () {
    document.readyState = 'interactive';
    document.dispatchEvent(newEvent('DOMContentLoaded'));
    document.readyState = 'complete';
    g.dispatchEvent(newEvent('load'));
  }, 0);
}
