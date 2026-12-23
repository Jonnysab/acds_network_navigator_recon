(function(){
  /* ACDS anomaly watcher: reports odd page behaviour to the Security tab. It only observes, it never changes what a page can do
     (wrappers call the original with the same arguments and return its result). */
  if (window.__acdsAnom) return;
  window.__acdsAnom = true;
  var H = location.hostname || '';
  var top_ = false; try { top_ = (window.top === window); } catch (e) {}
  var budget = 160, sent = {};
  var cut = function(x, n){ x = String(x); return x.length > n ? x.slice(0, n) + '...' : x; };
  var post = function(cat, sev, detail){
    try {
      if (budget <= 0) return;
      var k = cat + '|' + detail;
      if (sent[k]) return;
      sent[k] = 1; budget--;
      var d = top_ ? detail : '[frame ' + (H || '?') + '] ' + detail;
      window.webkit.messageHandlers.acdsProbe.postMessage('anom.' + cat + '|' + sev + '|' + cut(d, 220));
    } catch (e) {}
  };
  var hostOf = function(u){ try { return new URL(String(u), location.href).host; } catch (e) { return ''; } };
  var path_ = function(u){ try { var x = new URL(String(u), location.href); return x.host + x.pathname.slice(0, 40); } catch (e) { return cut(u, 60); } };

  /* ---- script errors, including "does not exist" mistakes ---- */
  var MISSING = /is not defined|Can't find variable|is not a function|is not a constructor|undefined is not|null is not|Cannot read propert|Cannot set propert|not an object|is undefined|is null/i;
  try {
    window.addEventListener('error', function(e){
      var t = e.target;
      if (t && t !== window && t.tagName) {
        var u = t.src || t.href || '';
        if (u) post('resource', 1, t.tagName.toLowerCase() + ' failed to load: ' + path_(u));
        return;
      }
      var m = String(e.message || 'error');
      if (/^Script error\.?$/.test(m)) post('script', 0, 'cross-origin script error (details hidden by the browser)');
      else if (MISSING.test(m)) post('missing', 1, cut(m, 120) + (e.lineno ? ' (line ' + e.lineno + ')' : ''));
      else post('script', 1, cut(m, 120) + (e.lineno ? ' (line ' + e.lineno + ')' : ''));
    }, true);
    window.addEventListener('unhandledrejection', function(e){
      var r = e.reason, m = r && (r.message || r.name) ? (r.name ? r.name + ': ' : '') + (r.message || '') : String(r);
      post(MISSING.test(m) ? 'missing' : 'script', 1, 'unhandled promise rejection: ' + cut(m, 110));
    });
  } catch (e) {}

  /* ---- timeouts: blocked page, timer storms, slow or failed requests ---- */
  try {
    var last = Date.now();
    setInterval(function(){
      var now = Date.now(), late = now - last - 500;
      last = now;
      if (late > 3000 && !document.hidden) post('timeout', 2, 'page scripts were unresponsive for about ' + Math.round(late / 1000) + ' s');
    }, 500);
    var timers = 0, tstart = Date.now();
    var oSI = window.setInterval, oST = window.setTimeout;
    window.setInterval = function(fn, ms){
      try { if ((ms === undefined || +ms < 10) && ++timers > 0) post('timer', 1, 'setInterval with a delay under 10 ms (busy loop)'); } catch (e) {}
      return oSI.apply(this, arguments);
    };
    window.setTimeout = function(fn, ms){
      try {
        timers++;
        if (Date.now() - tstart > 5000) { timers = 0; tstart = Date.now(); }
        else if (timers > 3000) { post('timer', 1, 'more than 3000 timers created in 5 s'); timers = 0; tstart = Date.now(); }
      } catch (e) {}
      return oST.apply(this, arguments);
    };
  } catch (e) {}
  var bad = function(kind, url, st){
    if (st >= 500) post('http', 2, kind + ' ' + path_(url) + ' -> HTTP ' + st);
    else if (st === 401 || st === 403) post('login', 1, kind + ' ' + path_(url) + ' -> HTTP ' + st + ' (not signed in or not allowed)');
    else if (st === 429) post('http', 1, kind + ' ' + path_(url) + ' -> HTTP 429 (rate limited)');
    else if (st === 404 || st === 410) post('http', 0, kind + ' ' + path_(url) + ' -> HTTP ' + st);
  };
  try {
    if (window.fetch) {
      var oF = window.fetch;
      window.fetch = function(input, init){
        var u = (input && input.url) || input, slow = null;
        try { slow = setTimeout(function(){ post('timeout', 1, 'fetch still waiting after 30 s: ' + path_(u)); }, 30000); } catch (e) {}
        var p = oF.apply(this, arguments);
        try {
          p.then(function(r){ if (slow) clearTimeout(slow); if (r && !r.ok) bad('fetch', u, r.status); },
                 function(err){
                   if (slow) clearTimeout(slow);
                   var n = err && err.name || '';
                   if (n === 'AbortError') post('timeout', 0, 'fetch aborted: ' + path_(u));
                   else if (n === 'TimeoutError') post('timeout', 1, 'fetch timed out: ' + path_(u));
                   else post('net', 1, 'fetch failed (network, CORS or blocked): ' + path_(u));
                 });
        } catch (e) {}
        return p;
      };
    }
  } catch (e) {}
  try {
    var oOpen = XMLHttpRequest.prototype.open;
    XMLHttpRequest.prototype.open = function(m, u){
      try {
        var x = this;
        x.addEventListener('timeout', function(){ post('timeout', 1, 'XHR timed out: ' + path_(u)); });
        x.addEventListener('error', function(){ post('net', 1, 'XHR failed (network, CORS or blocked): ' + path_(u)); });
        x.addEventListener('load', function(){ if (x.status >= 400) bad('XHR', u, x.status); });
      } catch (e) {}
      return oOpen.apply(this, arguments);
    };
  } catch (e) {}

  /* ---- cookies written by scripts ---- */
  try {
    var proto = Document.prototype, cd = Object.getOwnPropertyDescriptor(proto, 'cookie');
    if (cd && cd.set && cd.configurable) {
      var sets = 0, t0 = Date.now(), https = location.protocol === 'https:';
      Object.defineProperty(proto, 'cookie', {
        configurable: true, enumerable: cd.enumerable,
        get: function(){ return cd.get.call(this); },
        set: function(v){
          try {
            var s = String(v), parts = s.split(';'), nv = parts[0].split('='), name = nv[0].trim(), attrs = {};
            for (var i = 1; i < parts.length; i++) { var kv = parts[i].split('='); attrs[kv[0].trim().toLowerCase()] = kv.length > 1 ? kv.slice(1).join('=').trim() : true; }
            var nm = cut(name, 40);
            if (Date.now() - t0 > 10000) { sets = 0; t0 = Date.now(); }
            if (++sets > 40) post('cookie', 1, 'script wrote more than 40 cookies in 10 s');
            if (s.length > 4096) post('cookie', 1, 'cookie "' + nm + '" is larger than 4096 bytes and will be dropped');
            if ('expires' in attrs) {
              var t = Date.parse(attrs.expires);
              if (isNaN(t)) post('date', 2, 'cookie "' + nm + '" has an invalid Expires date: ' + cut(attrs.expires, 40));
              else if (t - Date.now() > 400 * 86400000) post('cookie', 1, 'cookie "' + nm + '" lives more than 400 days (expires ' + new Date(t).toISOString().slice(0, 10) + ')');
            }
            if ('max-age' in attrs) {
              var ma = Number(attrs['max-age']);
              if (isNaN(ma)) post('date', 2, 'cookie "' + nm + '" has an invalid Max-Age: ' + cut(attrs['max-age'], 30));
              else if (ma > 400 * 86400) post('cookie', 1, 'cookie "' + nm + '" Max-Age is more than 400 days');
            }
            var ss = String(attrs.samesite || '').toLowerCase();
            if (ss === 'none' && !('secure' in attrs)) post('cookie', 2, 'cookie "' + nm + '" is SameSite=None without Secure (browsers reject it)');
            if ('secure' in attrs && !https) post('cookie', 1, 'cookie "' + nm + '" is marked Secure but the page is not https');
            if (attrs.domain && typeof attrs.domain === 'string') {
              var dm = attrs.domain.replace(/^\./, '').toLowerCase();
              if (H && H !== dm && !H.endsWith('.' + dm)) post('cookie', 2, 'cookie "' + nm + '" sets Domain=' + dm + ' which is not this site (rejected)');
            }
            if (/^__Secure-/i.test(name) && !('secure' in attrs)) post('cookie', 2, 'cookie "' + nm + '" has the __Secure- prefix but no Secure flag');
            if (/^__Host-/i.test(name) && (!('secure' in attrs) || attrs.path !== '/' || attrs.domain)) post('cookie', 2, 'cookie "' + nm + '" breaks the __Host- rules (needs Secure, Path=/, no Domain)');
          } catch (e) {}
          return cd.set.call(this, v);
        }
      });
    }
  } catch (e) {}

  /* ---- elements a page keeps asking for that do not exist ---- */
  try {
    var miss = {}, nmiss = 0;
    var wrapQ = function(obj, fn, label){
      var o = obj[fn]; if (!o) return;
      obj[fn] = function(a){
        var r = o.apply(this, arguments);
        try {
          if (r === null && typeof a === 'string' && nmiss < 400) {
            var k = label + ' ' + cut(a, 60);
            if (!(k in miss)) { miss[k] = 0; nmiss++; }
            if (++miss[k] === 15) post('missing', 0, 'page looked up ' + k + ' 15+ times, it does not exist');
          }
        } catch (e) {}
        return r;
      };
    };
    wrapQ(Document.prototype, 'getElementById', 'id');
    wrapQ(Document.prototype, 'querySelector', 'selector');
    wrapQ(Element.prototype, 'querySelector', 'selector');
  } catch (e) {}

  /* ---- odd browsing behaviour ---- */
  try {
    var ps = 0, pt0 = Date.now();
    ['pushState', 'replaceState'].forEach(function(f){
      var o = history[f];
      history[f] = function(){
        try { if (Date.now() - pt0 > 10000) { ps = 0; pt0 = Date.now(); } if (++ps === 50) post('browsing', 1, 'history.' + f + ' called 50 times in 10 s (history flood)'); } catch (e) {}
        return o.apply(this, arguments);
      };
    });
  } catch (e) {}
  try {
    if (navigator.sendBeacon) {
      var ob = navigator.sendBeacon.bind(navigator), hosts = {};
      navigator.sendBeacon = function(u){ try { var h = hostOf(u); if (h && !hosts[h]) { hosts[h] = 1; post('privacy', 0, 'tracking beacon sent to ' + h); } } catch (e) {} return ob.apply(null, arguments); };
    }
  } catch (e) {}
  try {
    var cv = 0, tcv = Date.now(), flag = function(){ try { if (Date.now() - tcv > 5000) { cv = 0; tcv = Date.now(); } if (++cv === 3) post('privacy', 1, 'canvas pixels read back several times (possible fingerprinting)'); } catch (e) {} };
    var oTD = HTMLCanvasElement.prototype.toDataURL, oGI = CanvasRenderingContext2D.prototype.getImageData;
    HTMLCanvasElement.prototype.toDataURL = function(){ flag(); return oTD.apply(this, arguments); };
    CanvasRenderingContext2D.prototype.getImageData = function(){ flag(); return oGI.apply(this, arguments); };
  } catch (e) {}
  try {
    if (navigator.clipboard && navigator.clipboard.writeText) {
      var ow = navigator.clipboard.writeText.bind(navigator.clipboard);
      navigator.clipboard.writeText = function(t){ post('privacy', 2, 'page wrote to the clipboard (' + cut(t, 30) + ')'); return ow(t); };
    }
  } catch (e) {}
  try {
    if (navigator.geolocation && navigator.geolocation.getCurrentPosition) {
      var og = navigator.geolocation.getCurrentPosition.bind(navigator.geolocation);
      navigator.geolocation.getCurrentPosition = function(){ post('privacy', 1, 'page asked for your location'); return og.apply(null, arguments); };
    }
    if (window.Notification && Notification.requestPermission) {
      var on = Notification.requestPermission.bind(Notification);
      Notification.requestPermission = function(){ post('privacy', 1, 'page asked permission to show notifications'); return on.apply(null, arguments); };
    }
    if (navigator.mediaDevices && navigator.mediaDevices.getUserMedia) {
      var om = navigator.mediaDevices.getUserMedia.bind(navigator.mediaDevices);
      navigator.mediaDevices.getUserMedia = function(){ post('privacy', 2, 'page asked for the camera or microphone'); return om.apply(null, arguments); };
    }
  } catch (e) {}

  /* ---- DOM: hidden frames, login forms, date oddities ---- */
  var scanForms = function(){
    try {
      var pw = document.querySelectorAll('input[type=password]');
      if (!pw.length) return;
      var local = /^(localhost|127\.0\.0\.1|\[::1\])$/.test(H);
      if (location.protocol !== 'https:' && !local && top_) post('login', 3, 'password box on a page that is not https: the password would travel unencrypted');
      for (var i = 0; i < pw.length && i < 4; i++) {
        var f = pw[i].form;
        if (f && f.action) {
          var ah = hostOf(f.action);
          if (ah && ah !== location.host) post('login', 2, 'login form sends the password to a different site: ' + ah);
          if (/^http:/i.test(f.action) && location.protocol === 'https:') post('login', 3, 'https page submits its login form over plain http');
        }
        if (f && !f.__acdsAnom) {
          f.__acdsAnom = 1;
          f.addEventListener('submit', function(){ try { sessionStorage.setItem('__acds_login_try', String(Date.now())); } catch (e) {} }, true);
        }
      }
      var tried = 0; try { tried = +sessionStorage.getItem('__acds_login_try') || 0; } catch (e) {}
      if (tried && Date.now() - tried < 60000) {
        post('login', 1, 'a login form was shown again right after one was submitted (wrong password, blocked, or a login loop)');
        try { sessionStorage.removeItem('__acds_login_try'); } catch (e) {}
      }
    } catch (e) {}
  };
  var scanFrames = function(n){
    try {
      var fr = (n && n.querySelectorAll) ? n.querySelectorAll('iframe') : [];
      for (var i = 0; i < fr.length && i < 30; i++) {
        var r = fr[i].getBoundingClientRect(), cs = getComputedStyle(fr[i]);
        var hidden = (r.width <= 2 && r.height <= 2) || cs.display === 'none' || cs.visibility === 'hidden';
        var h = hostOf(fr[i].src);
        if (hidden && h && h !== location.host) post('browsing', 1, 'hidden iframe loading ' + h);
      }
    } catch (e) {}
  };
  var onReady = function(){
    try {
      if (top_) {
        var lm = Date.parse(document.lastModified);
        if (!isNaN(lm) && lm - Date.now() > 86400000) post('date', 1, 'page says it was modified in the future (' + document.lastModified + ')');
      }
      scanForms(); scanFrames(document);
      document.addEventListener('click', function(e){
        try {
          var t = e.target && e.target.closest ? e.target.closest('a,button,[role=button]') : null;
          if (t && /^\s*(log\s?out|sign\s?out|logout|signout)\s*$/i.test(t.textContent || '')) post('login', 0, 'sign-out clicked on ' + H);
        } catch (e2) {}
      }, true);
      if (window.MutationObserver) {
        var pending = false;
        new MutationObserver(function(){
          if (pending) return; pending = true;
          setTimeout(function(){ pending = false; scanForms(); scanFrames(document); }, 800);
        }).observe(document.documentElement, { childList: true, subtree: true });
      }
    } catch (e) {}
  };
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', onReady); else onReady();
})();
