(function(){
  if (window.__acdsProbe) return;
  window.__acdsProbe = true;
  var post = function(k, v){ try { window.webkit.messageHandlers.acdsProbe.postMessage(k + '|' + v); } catch(e){} };
  var cut = function(x, n){ x = String(x); return x.length > n ? x.slice(0, n) + '...' : x; };
  var top_ = false; try { top_ = (window.top === window); } catch(e) {}
  if (top_) {
    try {
      post('env', JSON.stringify({
        host: location.hostname, ua: navigator.userAgent, platform: navigator.platform, vendor: navigator.vendor,
        touch: navigator.maxTouchPoints, cores: navigator.hardwareConcurrency, mem: navigator.deviceMemory,
        lang: navigator.language, screen: screen.width + 'x' + screen.height + ' @' + window.devicePixelRatio,
        MediaSource: typeof window.MediaSource !== 'undefined',
        ManagedMediaSource: typeof window.ManagedMediaSource !== 'undefined',
        EME: typeof navigator.requestMediaKeySystemAccess === 'function',
        WebRTC: typeof window.RTCPeerConnection !== 'undefined',
        WebGL: typeof window.WebGLRenderingContext !== 'undefined',
        mediaCapabilities: !!navigator.mediaCapabilities,
        fullscreen: !!(document.fullscreenEnabled || document.webkitFullscreenEnabled),
        pip: !!document.pictureInPictureEnabled
      }));
    } catch(e) {}
  }
  try {
    if (window.MediaSource && MediaSource.isTypeSupported) {
      var ots = MediaSource.isTypeSupported.bind(MediaSource);
      MediaSource.isTypeSupported = function(t){ var r = ots(t); post('MSE.isTypeSupported', cut(t, 90) + ' => ' + r); return r; };
    }
  } catch(e) {}
  try {
    var cpt = HTMLMediaElement.prototype.canPlayType;
    HTMLMediaElement.prototype.canPlayType = function(t){ var r = cpt.call(this, t); post('canPlayType', cut(t, 90) + ' => ' + (r || '""')); return r; };
  } catch(e) {}
  try {
    if (navigator.requestMediaKeySystemAccess) {
      var orm = navigator.requestMediaKeySystemAccess.bind(navigator);
      navigator.requestMediaKeySystemAccess = function(ks, cfg){
        post('EME.request', ks + ' ' + cut(JSON.stringify(cfg), 100));
        var p = orm(ks, cfg);
        p.then(function(){ post('EME.result', ks + ' => granted'); }, function(e){ post('EME.result', ks + ' => DENIED ' + cut(e, 60)); });
        return p;
      };
    }
  } catch(e) {}
  try {
    if (navigator.mediaCapabilities && navigator.mediaCapabilities.decodingInfo) {
      var odi = navigator.mediaCapabilities.decodingInfo.bind(navigator.mediaCapabilities);
      navigator.mediaCapabilities.decodingInfo = function(cfg){
        var p = odi(cfg);
        var d = ''; try { d = cut(JSON.stringify(cfg), 110); } catch(e) {}
        p.then(function(r){ post('mediaCapabilities', d + ' => supported=' + r.supported + ' smooth=' + r.smooth + ' efficient=' + r.powerEfficient); }, function(e){ post('mediaCapabilities', d + ' => ERROR ' + cut(e, 60)); });
        return p;
      };
    }
  } catch(e) {}
  try {
    var last = {};
    ['waiting', 'stalled', 'error', 'playing', 'suspend'].forEach(function(ev){
      document.addEventListener(ev, function(e){
        var t = e.target;
        if (!t || !t.tagName || !/^(VIDEO|AUDIO)$/.test(t.tagName)) return;
        var now = Date.now();
        if (last[ev] && now - last[ev] < 3000) return;
        last[ev] = now;
        var extra = '';
        if (ev === 'error' && t.error) extra = ' code=' + t.error.code + ' ' + cut(t.error.message || '', 60);
        post('media.' + ev, cut(t.currentSrc || t.src || '(MSE)', 60) + extra);
      }, true);
    });
  } catch(e) {}
})();
