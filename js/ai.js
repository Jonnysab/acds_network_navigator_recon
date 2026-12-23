(function(){
  if (window.__acds) return;
  var D = document, refN = 0, MAXEL = 80;
  var SEL = 'a[href],button,input,select,textarea,summary,[role=button],[role=link],[role=tab],[role=checkbox],[role=menuitem],[role=option],[onclick],[contenteditable=""],[contenteditable=true]';
  function vis(el) {
    try {
      var r = el.getBoundingClientRect();
      if (r.width <= 0 || r.height <= 0) return false;
      var s = getComputedStyle(el);
      return s.visibility !== 'hidden' && s.display !== 'none' && s.opacity !== '0';
    } catch (e) { return false; }
  }
  function clip(s, n) { s = String(s == null ? '' : s).replace(/\s+/g, ' ').trim(); return s.length > n ? s.slice(0, n - 1) + '…' : s; }
  function labelOf(el) {
    var t = el.getAttribute('aria-label') || '';
    if (!t && el.labels && el.labels.length) t = el.labels[0].innerText;
    if (!t) t = el.getAttribute('placeholder') || '';
    if (!t) t = el.getAttribute('title') || '';
    var tag = el.tagName.toLowerCase();
    if (!t && (tag === 'button' || tag === 'a' || tag === 'summary' || el.getAttribute('role'))) t = el.innerText || el.textContent || '';
    if (!t && tag === 'input' && /^(button|submit|reset)$/i.test(el.type)) t = el.value;
    if (!t && tag === 'a') { var im = el.querySelector('img[alt]'); if (im) t = im.alt; }
    if (!t) t = el.getAttribute('name') || el.id || '';
    return clip(t, 70);
  }
  function refOf(el) {
    var r = el.getAttribute('data-acds-ref');
    if (!r) { r = String(++refN); el.setAttribute('data-acds-ref', r); }
    return +r;
  }
  function byRef(n) { return D.querySelector('[data-acds-ref="' + String(+n) + '"]'); }
  function kind(el) {
    var tag = el.tagName.toLowerCase();
    if (tag === 'a') return 'link';
    if (tag === 'button' || el.getAttribute('role') === 'button' || tag === 'summary') return 'button';
    if (tag === 'select') return 'select';
    if (tag === 'textarea') return 'textarea';
    if (tag === 'input') {
      var ty = (el.type || 'text').toLowerCase();
      if (ty === 'submit' || ty === 'button' || ty === 'reset' || ty === 'image') return 'button';
      if (ty === 'checkbox' || ty === 'radio') return ty;
      return 'input:' + ty;
    }
    return el.getAttribute('role') || 'element';
  }
  function read(maxChars) {
    var out = { url: location.href, title: D.title || '', elements: [], total: 0, password_fields: 0 };
    var txt = D.body ? (D.body.innerText || '') : '';
    out.text = clip(txt, Math.max(200, Math.min(maxChars || 3000, 20000)));
    var all = D.querySelectorAll(SEL), n = 0;
    for (var i = 0; i < all.length; i++) {
      var el = all[i];
      if (el.tagName === 'INPUT' && el.type === 'hidden') continue;
      if (el.disabled || !vis(el)) continue;
      out.total++;
      if (el.tagName === 'INPUT' && el.type === 'password') out.password_fields++;
      if (n >= MAXEL) continue;
      var k = kind(el), o = { r: refOf(el), k: k, l: labelOf(el) };
      if (el.tagName === 'A') { try { o.h = clip(el.href, 120); } catch (e) {} }
      if (/^input:/.test(k) && k !== 'input:password' && el.value) o.v = clip(el.value, 60);
      if (k === 'textarea' && el.value) o.v = clip(el.value, 60);
      if (k === 'select') o.v = clip(el.options && el.selectedIndex >= 0 ? el.options[el.selectedIndex].text : '', 40);
      if ((k === 'checkbox' || k === 'radio')) o.c = !!el.checked;
      out.elements.push(o); n++;
    }
    out.scroll = { y: Math.round(window.scrollY), h: Math.round(D.documentElement.scrollHeight), vh: Math.round(window.innerHeight) };
    return out;
  }
  function setVal(el, v) {
    var proto = el.tagName === 'TEXTAREA' ? HTMLTextAreaElement.prototype : HTMLInputElement.prototype;
    var d = Object.getOwnPropertyDescriptor(proto, 'value');
    if (d && d.set) d.set.call(el, v); else el.value = v;
    el.dispatchEvent(new Event('input', { bubbles: true }));
    el.dispatchEvent(new Event('change', { bubbles: true }));
  }
  function pressEnter(el) {
    ['keydown', 'keypress', 'keyup'].forEach(function (t) {
      el.dispatchEvent(new KeyboardEvent(t, { key: 'Enter', code: 'Enter', keyCode: 13, which: 13, bubbles: true, cancelable: true }));
    });
  }
  function submitOf(el) {
    var f = el.form || el.closest('form');
    if (f) { try { if (f.requestSubmit) f.requestSubmit(); else f.submit(); return true; } catch (e) {} }
    return false;
  }
  function click(n) {
    var el = byRef(n);
    if (!el) return { ok: false, err: 'no element with ref ' + n + ' (read the page again: refs change after navigation)' };
    if (!vis(el)) return { ok: false, err: 'element ' + n + ' is not visible' };
    var what = kind(el) + ' "' + labelOf(el) + '"';
    try { el.scrollIntoView({ block: 'center' }); } catch (e) {}
    el.click();
    return { ok: true, what: what };
  }
  function type(n, text, submit) {
    var el = byRef(n);
    if (!el) return { ok: false, err: 'no element with ref ' + n };
    var tag = el.tagName;
    if (tag === 'INPUT' && /^(password|hidden|file)$/i.test(el.type)) return { ok: false, err: 'refused: password, hidden and file fields cannot be typed into by the assistant (use the login tool for passwords)' };
    if (!vis(el)) return { ok: false, err: 'element ' + n + ' is not visible' };
    if (tag === 'INPUT' || tag === 'TEXTAREA') {
      el.focus(); setVal(el, String(text));
    } else if (el.isContentEditable) {
      el.focus(); try { D.execCommand('selectAll'); D.execCommand('insertText', false, String(text)); } catch (e) { el.textContent = String(text); }
    } else return { ok: false, err: 'element ' + n + ' is not a text field' };
    if (submit) { pressEnter(el); if (tag === 'INPUT' || tag === 'TEXTAREA') submitOf(el); }
    return { ok: true, what: 'typed into "' + labelOf(el) + '"' + (submit ? ' and pressed Enter' : '') };
  }
  function select(n, v) {
    var el = byRef(n);
    if (!el || el.tagName !== 'SELECT') return { ok: false, err: 'ref ' + n + ' is not a select box' };
    v = String(v).toLowerCase();
    for (var i = 0; i < el.options.length; i++) {
      var o = el.options[i];
      if (o.value.toLowerCase() === v || o.text.trim().toLowerCase() === v) {
        el.selectedIndex = i; el.dispatchEvent(new Event('input', { bubbles: true })); el.dispatchEvent(new Event('change', { bubbles: true }));
        return { ok: true, what: 'selected "' + o.text.trim() + '"' };
      }
    }
    return { ok: false, err: 'no option "' + v + '"' };
  }
  function scroll(dir) {
    var vh = window.innerHeight, y0 = window.scrollY;
    if (dir === 'top') window.scrollTo(0, 0);
    else if (dir === 'bottom') window.scrollTo(0, D.documentElement.scrollHeight);
    else if (dir === 'up') window.scrollBy(0, -Math.round(vh * 0.8));
    else window.scrollBy(0, Math.round(vh * 0.8));
    return { ok: true, y: Math.round(window.scrollY), moved: Math.round(window.scrollY - y0), h: D.documentElement.scrollHeight, vh: vh };
  }
  /* ---- login fill: called by the browser with credentials it released for exactly this host ---- */
  function fieldsForLogin() {
    var pw = [].filter.call(D.querySelectorAll('input[type=password]'), function (e) { return !e.disabled && vis(e); });
    var cand = [].filter.call(D.querySelectorAll('input'), function (e) {
      var ty = (e.type || 'text').toLowerCase();
      return !e.disabled && !e.readOnly && /^(text|email|tel|)$/.test(ty) && vis(e);
    });
    var user = null, scope = pw.length ? (pw[0].form || D) : D;
    var inScope = cand.filter(function (e) { return scope === D || e.form === scope; });
    var score = function (e) {
      var s = (e.autocomplete || '') + ' ' + (e.name || '') + ' ' + (e.id || '') + ' ' + (e.getAttribute('aria-label') || '') + ' ' + (e.placeholder || '');
      s = s.toLowerCase();
      var v = 0;
      if (/username|email/.test(e.autocomplete || '')) v += 5;
      if (/user|email|login|account|mail|phone|identifier/.test(s)) v += 3;
      if (/search|query|captcha|code/.test(s)) v -= 6;
      if (pw.length && (e.compareDocumentPosition(pw[0]) & Node.DOCUMENT_POSITION_FOLLOWING)) v += 2;
      return v;
    };
    inScope.sort(function (a, b) { return score(b) - score(a); });
    if (inScope.length && score(inScope[0]) > 0) user = inScope[0];
    return { pw: pw, user: user };
  }
  function fill(host, u, p, submit) {
    if (location.hostname.toLowerCase().replace(/\.$/, '') !== String(host).toLowerCase()) return { ok: false, err: 'page host changed' };
    var f = fieldsForLogin(), did = [];
    if (!f.pw.length && !f.user) return { ok: false, err: 'no login fields on this page' };
    if (f.user && u) { f.user.focus(); setVal(f.user, u); did.push('username'); }
    if (f.pw.length && p) { f.pw[0].focus(); setVal(f.pw[0], p); did.push('password'); }
    if (!did.length) return { ok: false, err: 'nothing to fill' };
    var step = !f.pw.length;
    if (submit) {
      var last = f.pw.length ? f.pw[0] : f.user, form = last.form, btn = null;
      if (form) btn = form.querySelector('button[type=submit],input[type=submit],button:not([type])');
      if (btn && vis(btn)) btn.click();
      else if (!submitOf(last)) pressEnter(last);
    }
    return { ok: true, filled: did, step_only: step, submitted: !!submit };
  }
  window.__acds = { read: read, click: click, type: type, select: select, scroll: scroll, fill: fill };
})();
