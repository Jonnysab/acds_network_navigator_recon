window.onerror = function(msg, url, line) {
  window.webkit.messageHandlers.auditLogger.postMessage('SCRIPT EXCEPTION: ' + msg + ' line:' + line);
};
window.alert = function(txt) { window.webkit.messageHandlers.auditLogger.postMessage('KILLED POPUP LOOP ATTEMPT: ' + txt); };
window.confirm = function(txt) { window.webkit.messageHandlers.auditLogger.postMessage('MUTED CONFIRM DIALOG: ' + txt); return true; };
window.prompt = function(txt) { window.webkit.messageHandlers.auditLogger.postMessage('MUTED PROMPT DIALOG: ' + txt); return ''; };
(function(){
  let local_host = window.location.hostname;
  window.ACDS_AUTHENTICATION_EXEMPT = false;
  const true_cookie_descriptor = Object.getOwnPropertyDescriptor(Document.prototype, 'cookie') ||
                                 Object.getOwnPropertyDescriptor(HTMLDocument.prototype, 'cookie');
  Object.defineProperty(document, 'cookie', {
    get: function() {
      return true_cookie_descriptor.get.call(document);
    },
    set: function(val) {
      if (local_host.includes('google.com') || local_host.includes('youtube.com')) {
        true_cookie_descriptor.set.call(document, val);
      } else {
        window.webkit.messageHandlers.auditLogger.postMessage('AUDIT COOKIE ATTEMPT: ' + val.substring(0, 60));
        true_cookie_descriptor.set.call(document, val);
      }
    }
  });
  console.log = (function(oldLog){
    return function(text){
      if(typeof text === 'string' && (text.includes('{') || text.includes('['))) {
        window.webkit.messageHandlers.auditLogger.postMessage('JSON MATRIX DETECTION: ' + text.substring(0,60));
      }
      oldLog.apply(console, arguments);
    };
  })(console.log);
})();
