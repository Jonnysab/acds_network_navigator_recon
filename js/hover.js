/* Enforce User Mouse Event Focus Supremacy & Neutralise Parasitic Script Hovers */
(function(){
  const custom_hook_listener = EventTarget.prototype.addEventListener;
  EventTarget.prototype.addEventListener = function(type, callback, options) {
    if (['mouseenter', 'mouseover', 'pointerover', 'mousemove'].includes(type)) {
      return;
    }
    return custom_hook_listener.apply(this, arguments);
  };
})();
