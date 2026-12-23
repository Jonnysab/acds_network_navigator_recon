(function(){
  /* runs in the page world at document start, before page scripts: keep our own references to what we need */
  var NONCE = '@NONCE@';
  var wk = window.webkit, mh = wk && wk.messageHandlers && wk.messageHandlers.acdsLogin;
  if (!mh || window !== window.top) return;
  var post = mh.postMessage.bind(mh), stringify = JSON.stringify, setT = window.setTimeout.bind(window);
  var qsa = Document.prototype.querySelectorAll, eqsa = Element.prototype.querySelectorAll, D = document, host = function () { return String(location.hostname).toLowerCase(); };
  var gcs = window.getComputedStyle.bind(window);
  function vis(el) {
    try { var r = el.getBoundingClientRect(); if (r.width <= 0 || r.height <= 0) return false; var s = gcs(el); return s.visibility !== 'hidden' && s.display !== 'none'; } catch (e) { return false; }
  }
  function send(o) { o.n = NONCE; o.h = host(); try { post(stringify(o)); } catch (e) {} }
  function pwFields() { return [].filter.call(qsa.call(D, 'input[type=password]'), function (e) { return !e.disabled && vis(e); }); }
  function userFor(pw) {
    var scope = pw.form || D;
    var c = [].filter.call((scope === D ? qsa : eqsa).call(scope, 'input'), function (e) {
      var t = (e.type || 'text').toLowerCase();
      return /^(text|email|tel|)$/.test(t) && !e.disabled && vis(e) && e.value && (e.compareDocumentPosition(pw) & Node.DOCUMENT_POSITION_FOLLOWING);
    });
    return c.length ? c[c.length - 1].value : '';
  }
  var lastForms = -1, posts = 0;
  function announce() {
    var n = pwFields().length;
    if (n !== lastForms && posts < 12) { lastForms = n; posts++; send({ t: 'forms', pw: n }); }
  }
  var lastSubmit = 0;
  function captured() {
    var now = Date.now();
    if (now - lastSubmit < 1500) return;
    try {
    var f = pwFields().filter(function (e) { return e.value; });
    if (!f.length) return;
    lastSubmit = now;
    var pw = f[f.length - 1];
    /* sign-up / change-password forms have two or three password boxes: remember the one that is the "new" value */
    send({ t: 'submit', u: userFor(pw), p: pw.value, multi: f.length });
    } catch (e) {}
  }
  D.addEventListener('submit', function () { captured(); }, true);
  D.addEventListener('click', function (e) {
    var b = e.target && e.target.closest ? e.target.closest('button,input[type=submit],input[type=button],[role=button]') : null;
    if (b && pwFields().length) setT(captured, 0);
  }, true);
  D.addEventListener('keydown', function (e) { if (e.key === 'Enter' && e.target && e.target.type === 'password') captured(); }, true);
  function start() {
    announce();
    try { new MutationObserver(function () { setT(announce, 300); }).observe(D.documentElement, { childList: true, subtree: true }); } catch (e) {}
  }
  if (D.readyState === 'loading') D.addEventListener('DOMContentLoaded', start); else start();
})();
