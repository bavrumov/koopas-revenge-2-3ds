/* builtins.h: the builtin names the runtime knows. Each gets an id, stored on
 * its interned string (Str.bid), so a method call dispatches with a switch. */
#ifndef BUILTINS_H
#define BUILTINS_H

#define BUILTIN_NAMES(X) \
    /* MovieClip */ \
    X(gotoAndStop) X(gotoAndPlay) X(play) X(stop) X(nextFrame) X(prevFrame) X(hitTest) \
    X(attachMovie) X(swapDepths) X(getNextHighestDepth) X(removeMovieClip) X(unloadMovie) \
    X(getBytesLoaded) X(getBytesTotal) X(getDepth) X(getBounds) X(getRect) X(localToGlobal) \
    X(globalToLocal) X(duplicateMovieClip) X(createEmptyMovieClip) X(startDrag) X(stopDrag) \
    X(getURL) X(stopAllSounds) X(setMask) X(toString) X(valueOf) X(getInstanceAtDepth) \
    X(createTextField) X(loadMovie) X(getSWFVersion) X(attachAudio) X(clear) \
    /* Math */ \
    X(abs) X(floor) X(ceil) X(round) X(random) X(sqrt) X(sin) X(cos) X(tan) X(atan) X(atan2) \
    X(asin) X(acos) X(exp) X(log) X(pow) X(min) X(max) \
    /* Key, Mouse */ \
    X(isDown) X(getCode) X(getAscii) X(isToggled) X(addListener) X(removeListener) X(show) X(hide) \
    /* SharedObject */ \
    X(getLocal) X(flush) X(getSize) \
    /* Array */ \
    X(push) X(pop) X(shift) X(unshift) X(splice) X(slice) X(join) X(concat) X(reverse) X(sort) \
    X(sortOn) \
    /* String */ \
    X(substr) X(substring) X(charAt) X(charCodeAt) X(indexOf) X(lastIndexOf) X(split) \
    X(toUpperCase) X(toLowerCase) X(fromCharCode) \
    /* Color */ \
    X(setTransform) X(getTransform) X(setRGB) X(getRGB) \
    /* Object, Function */ \
    X(hasOwnProperty) X(addProperty) X(registerClass) X(watch) X(unwatch) \
    X(isPropertyEnumerable) X(call) X(apply) \
    /* ContextMenu, System.security */ \
    X(hideBuiltInItems) X(allowDomain) X(allowInsecureDomain) X(loadPolicyFile) \
    /* global functions */ \
    X(getTimer) X(isNaN) X(isFinite) X(parseInt) X(parseFloat) X(Number) X(String) X(Boolean) \
    X(int) X(trace) X(escape) X(unescape) X(setInterval) X(clearInterval) X(updateAfterEvent) \
    X(ASSetPropFlags) X(getVersion) X(fscommand) X(chr) X(ord) X(targetPath) \
    /* classes */ \
    X(Array) X(Object) X(Color) X(MovieClip) X(Function) X(Sound) X(ContextMenu) \
    X(ContextMenuItem) X(Date) X(TextField) X(Button) X(LocalConnection) X(XML) X(LoadVars) \
    /* Sound (no Sound objects play: the movie's sounds are on its timelines) */ \
    X(attachSound) X(start) X(setVolume) X(getVolume) X(setPan)

enum {
#define X(n) B_##n,
    BUILTIN_NAMES(X)
#undef X
    B_COUNT
};

#endif
