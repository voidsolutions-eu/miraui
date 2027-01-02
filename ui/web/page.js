// what miraui does in the page it runs in, for the .cpp files next to this one. emscripten puts it in an app's .js.
// a page that has a canvas for the app (Module.canvas) says how big it is. in one that hasn't, the app's window is in front of the page like
// one on a screen: it can be moved, pulled at its edges and maximized. the app's other windows always are

const library = {
    $miraui__deps: ['$stringToNewUTF8', '$UTF8ToString', '$lengthBytesUTF8', 'free', 'miraui_page_is', 'miraui_turn', 'miraui_mouse', 'miraui_mouse_left', 'miraui_button', 'miraui_wheel', 'miraui_key', 'miraui_holds', 'miraui_text',
        'miraui_composing', 'miraui_pasted', 'miraui_focused', 'miraui_used', 'miraui_selected', 'miraui_given_text', 'miraui_preferences', 'miraui_fullscreen_is', 'miraui_restored', 'miraui_touch', 'miraui_stays', 'miraui_leaves'],
    $miraui: {
        windows: [],      // of the app, from the back to the front, see add()
        gl: null,         // the graphics device, in the first one's canvas
        lost: false,      // the browser took that away for now
        alone: false,     // nothing else is in the page: its title is the app's, and the app has the keyboard from the start
        ratio: 1,         // the display's pixels for one of css
        frame: 0,         // the next one the browser was asked for, or the time that's waited until then
        timer: 0,
        copies: null,     // the text that's on its way to the clipboard
        kept: {},         // what the browser has of the app's files, as far as it's known here
        after_frame: null, // $miraui_files looks what was written in it
        pastes_files: null,
        touched: false,   // there's a finger, so it may be a phone
        by_app: false,    // the keyboard goes somewhere because of the app, not of a screen reader
        stops: [],        // what to undo when the app ends

        listen(stops, target, kinds, f, options) {
            const unless_stopped = (e) => { ABORT || f(e); }; // something went wrong in the app
            for (const kind of kinds.split(' ')) {
                target.addEventListener(kind, unless_stopped, options);
                stops.push(() => target.removeEventListener(kind, unless_stopped, options));
            }
        },
        say(f, id, text) { // a text to one of the windows
            const utf8 = stringToNewUTF8(text);
            f(id, utf8);
            _free(utf8);
        },

        // frames: one is built when the app says it's due, or something happened. the browser calls when the display is ready for it
        turn() {
            miraui.stop_waiting();
            if (miraui.lost || !miraui.windows.length || ABORT)
                return;
            const seconds = _miraui_turn();
            miraui.after_frame?.();
            if (seconds >= 0 && !miraui.frame)
                seconds < 0.02 ? miraui.wake() : miraui.timer = setTimeout(miraui.wake, seconds * 1000 - 8);
        },
        wake() {
            clearTimeout(miraui.timer);
            miraui.timer = 0;
            if (!miraui.frame && !miraui.lost && miraui.windows.length)
                miraui.frame = requestAnimationFrame(miraui.turn);
        },
        stop_waiting() {
            clearTimeout(miraui.timer);
            cancelAnimationFrame(miraui.frame);
            miraui.frame = miraui.timer = 0;
        },

        measure() { // the page, and the place it has for the first window
            miraui.ratio = devicePixelRatio || 1;
            const { own, canvas, described } = miraui.of(0), at = canvas.getBoundingClientRect();
            if (!own)
                Object.assign(described.style, { left: at.left + 'px', top: at.top + 'px', width: at.width + 'px', height: at.height + 'px' });
            const exact = (size) => Math.round(size * miraui.ratio);
            _miraui_page_is(miraui.ratio, exact(innerWidth), exact(innerHeight), exact(at.left), exact(at.top), own ? 0 : exact(canvas.clientWidth), own ? 0 : exact(canvas.clientHeight));
        },
        resized() { // the frame that fits comes right away, or the browser shows the last one stretched
            if (!miraui.of(0))
                return;
            miraui.measure();
            miraui.turn();
        },

        // windows. each is a canvas and what nobody sees: described has an element for everything in it, for screen readers, and the one that has
        // the keyboard in the app has it in the page. a text box is a text field there, for input methods, the clipboard and phones as well
        of(id) { return miraui.windows.find((window) => window.id === id); }, // what the .cpp files call it, the first one is 0
        add(id, place, apart) { // place is the page's canvas for it. without one it's in front of the page, like a window on a screen
            const canvas = place || document.createElement('canvas'), described = document.createElement('div'), spare = miraui.text_field();
            const window = { id, canvas, described, apart, own: !place, focused: false, composing: false, preview: null, stops: [],
                things: new Map([[0, described]]), keyboard: 0, // the elements, by what the .cpp files call them, and the one that has it
                spare, text: spare, // the text field that's typed into, the spare one for a text box that hasn't told about itself
                takes_text: false, text_at: [0, 0, 0, 0], // the app does, and where
                box: { words: '', from: 0, to: 0 }, filled: null }; // what it has there, and what the text field got of it
            canvas.tabIndex = -1; // what gets it there goes on to described
            canvas.setAttribute('aria-hidden', 'true');
            Object.assign(canvas.style, { outline: 'none', touchAction: 'pinch-zoom' });
            Object.assign(described, { tabIndex: 0, translate: false }); // the canvas doesn't show it in another language
            Object.assign(described.style, { position: 'fixed', overflow: 'clip', contain: 'strict', opacity: 0, outline: 'none', pointerEvents: 'none', zIndex: -1, font: '10px sans-serif' }); // smaller than in the app, so a text has no more lines
            spare.setAttribute('aria-hidden', 'true');
            described.append(spare);
            if (!place) {
                Object.assign(canvas.style, { position: 'fixed', left: 0, top: 0, boxShadow: '0 10px 40px #0008' });
                document.body.append(canvas);
            }
            canvas.after(described);
            miraui.windows.push(window);
            miraui.raise(window);
            miraui.fill(window);
            miraui.hear(window);
        },
        remove(window) {
            for (const stop of window.stops)
                stop();
            miraui.windows = miraui.windows.filter((one) => one !== window);
            window.preview?.remove();
            window.described.remove();
            if (window.own)
                window.canvas.remove();
        },
        raise(window) { // the first one brings those along that stay above it. nothing is ever in front of them that's in the page itself
            if (!window.own)
                return;
            const along = miraui.windows.filter((one) => one === window || window.id === 0 && !one.apart);
            miraui.windows = [...miraui.windows.filter((one) => !along.includes(one)), ...along];
            miraui.windows.forEach(({ own, canvas }, i) => { if (own) canvas.style.zIndex = 1000 + 2 * i; }); // a preview goes between two of them
        },

        fills_screen({ id, canvas }) { return id === 0 && miraui.alone ? document.documentElement : canvas; }, // in full screen. the others are in front of the whole page then

        // the keyboard
        has_keyboard({ described }) { return document.hasFocus() && described.contains(document.activeElement); },
        place_keyboard({ described, spare, text, takes_text, things, keyboard }) { // where the app has it, if the window does
            const there = takes_text || text !== spare ? text : things.get(keyboard);
            if (document.activeElement === there || !described.contains(document.activeElement))
                return;
            spare.setAttribute('aria-hidden', there !== spare);
            miraui.focus(there);
        },
        focus(element) {
            miraui.by_app = true;
            element.focus({ preventScroll: true });
            miraui.by_app = false;
        },

        // text
        text_field() {
            const text = document.createElement('textarea');
            Object.assign(text.style, { border: 0, padding: 0, margin: 0, resize: 'none', outline: 'none', overflow: 'hidden', whiteSpace: 'pre', fontSize: '16px' });
            Object.assign(text, { autocomplete: 'off', autocapitalize: 'off', spellcheck: false, tabIndex: -1 });
            text.setAttribute('autocorrect', 'off');
            return text;
        },
        types_into(window, box) { // which of the app's text boxes. 0 when it's none, or not one of those that are described
            const element = window.things.get(box);
            window.text = box && element?.type === 'textarea' ? element : window.spare;
            miraui.place_text(window);
            miraui.fill(window);
        },
        place_text({ text, text_at: [x, y, width, height] }) { // where the app's text cursor is, input methods show their words next to it
            const { ratio } = miraui;
            Object.assign(text.style, { position: 'fixed', left: x / ratio + 'px', top: y / ratio + 'px', width: Math.max(width / ratio, 1) + 'px', height: height / ratio + 'px' });
        },
        fill(window) { // the text field, with what's in the app's. a phone's keyboard has to find something there to delete it, but would go on with a word
            if (window.composing)
                return;
            const { text, box } = window, { words, from, to, back } = window.filled = miraui.touched ? { words: ' ', from: 1, to: 1 } : box;
            if (text.value !== words)
                text.value = words;
            if (text.selectionStart !== from || text.selectionEnd !== to)
                text.setSelectionRange(from, to, back ? 'backward' : 'forward');
        },
        take_text(window) { // what was typed into it. it may also have replaced something, like the letter before it with one that has an accent
            const { id, text, filled: { words, from, to } } = window, now = text.value, at = text.selectionEnd;
            const end = Math.max(words.length - (now.length - at), to); // what's after the cursor is as it was
            let begin = 0;
            while (begin < from && begin < at && now[begin] === words[begin])
                begin++;
            const typed = now.slice(begin, at), gone = from === to ? [[words.slice(begin, from), 8], [words.slice(to, end), 46]] : typed ? [] : [[' ', 8]]; // what was selected is replaced
            for (const [letters, key] of gone)
                for (const _ of letters)
                    for (const down of [true, false])
                        _miraui_key(id, key, down);
            window.filled = { words: now, from: at, to: at }; // the app has the same soon, or says what it has
            if (miraui.touched)
                miraui.fill(window);
            miraui.say(_miraui_text, id, typed);
        },
        suggests({ things, text }, list, row) { // what's picked in the list under what's typed, 0 when there's none
            for (const [name, value] of [['aria-controls', list && things.get(list)?.id], ['aria-activedescendant', row && things.get(row)?.id], ['aria-autocomplete', row && 'list']])
                value ? text.setAttribute(name, value) : text.removeAttribute(name);
        },
        code(e) { // windows' key codes, which are what most browsers have as well. 0 for none
            const firefox = { 59: 186, 61: 187, 173: 189, 224: 91 };
            const code = firefox[e.keyCode] || e.keyCode;
            if (e.key === 'Meta' || code === 91 || code === 92) // a mac's command key does what ctrl does elsewhere
                return miraui.mac ? 17 : 91;
            return miraui.mac && code === 17 ? 91 : code < 255 ? code : 0;
        },
        for_browser(e) { // what people expect to work in every page
            const control = e.ctrlKey || e.metaKey;
            if (control && e.shiftKey && 'CIJKMNRT'.includes(e.key.toUpperCase()))
                return true;
            return control && !e.altKey && ['r', 't', 'n', 'w', 'l', '+', '-', '=', '0', 'Tab'].includes(e.key) || ['F5', 'F11', 'F12'].includes(e.key) || e.altKey && !control && ['ArrowLeft', 'ArrowRight', 'Home'].includes(e.key) && !miraui.mac;
        },
        pastes(e) { return (e.ctrlKey || e.metaKey) && !e.altKey && e.key.toLowerCase() === 'v' || e.shiftKey && e.key === 'Insert'; },
        key({ id }, e, down) {
            const code = miraui.code(e), { mac } = miraui;
            const held = { 16: e.shiftKey, 17: mac ? e.metaKey : e.ctrlKey, 18: e.altKey, 91: mac ? e.ctrlKey : e.metaKey }, is_one = code in held;
            if (is_one)
                held[code] = down;
            _miraui_holds(id, held[16], held[17], held[18], held[91]); // they may have gone down or up while another page had the keyboard
            if (code && !is_one && !(down && miraui.pastes(e))) // the browser only tells what's in the clipboard after this, see 'paste'
                _miraui_key(id, code, down);
        },
        key_down(window, e) {
            if (e.isComposing || e.keyCode === 229 || miraui.for_browser(e)) // 229: the input method or the phone's keyboard has it
                return;
            miraui.key(window, e, true);
            if (miraui.pastes(e))
                return;
            const in_text = document.activeElement === window.text, types = [...e.key].length === 1 && (!(e.ctrlKey || e.metaKey || e.altKey) || e.getModifierState('AltGraph'));
            if (!in_text && types)
                miraui.say(_miraui_text, window.id, e.key);
            if (!in_text || !(types || e.key === 'Dead'))
                e.preventDefault();
            if ((e.ctrlKey || e.metaKey) && 'cx'.includes(e.key.toLowerCase())) // some only let it copy right now
                miraui.turn();
            else
                miraui.wake();
        },
        key_up(window, e) {
            miraui.key(window, e, false);
            if (e.key === 'Meta' && miraui.mac) // those that were held with it never come up
                _miraui_key(window.id, 0, false);
            miraui.wake();
        },

        hear(window) { // what happens in it
            const { id, canvas, described, stops } = window, { listen, wake, turn } = miraui;
            const exact = (size) => Math.round(size * miraui.ratio);
            const mouse = (e) => _miraui_mouse(id, exact(e.offsetX), exact(e.offsetY), exact(e.clientX), exact(e.clientY));
            const touch = (what, e) => _miraui_touch(id, what, exact(e.offsetX), exact(e.offsetY), e.timeStamp / 1000);
            let tapped = false;
            listen(stops, canvas, 'pointermove pointerenter', (e) => {
                if (!e.isPrimary)
                    return;
                e.pointerType === 'touch' ? touch(1, e) : mouse(e);
                wake();
            });
            listen(stops, canvas, 'pointerdown', (e) => {
                if (!e.isPrimary)
                    return;
                canvas.setPointerCapture(e.pointerId);
                miraui.raise(window);
                if (!miraui.has_keyboard(window))
                    miraui.focus(described);
                e.preventDefault(); // the focus stays where it is, the text field's when a box is clicked again
                mouse(e);
                if (e.pointerType === 'touch') {
                    if (!miraui.touched) {
                        miraui.touched = true;
                        miraui.windows.forEach(miraui.fill);
                    }
                    touch(0, e);
                }
                else
                    _miraui_button(id, e.button, true);
                wake();
            });
            listen(stops, canvas, 'pointerup', (e) => {
                if (!e.isPrimary)
                    return;
                mouse(e);
                e.pointerType === 'touch' ? tapped = touch(2, e) : _miraui_button(id, e.button, false);
                turn(); // right now: a browser only lets it copy, open a link or show a phone's keyboard while it says that something was clicked
            });
            listen(stops, canvas, 'touchend', () => { // right after it. a phone shows its keyboard for a field that gets the focus in here, not for one that has it
                const { text } = window;
                if (tapped && document.activeElement === text) {
                    text.blur();
                    miraui.focus(text);
                }
                tapped = false;
            });
            listen(stops, canvas, 'pointercancel', (e) => {
                if (e.isPrimary)
                    touch(3, e);
                wake();
            });
            listen(stops, canvas, 'pointerleave', (e) => {
                if (e.pointerType !== 'touch')
                    _miraui_mouse_left(id);
                wake();
            });
            listen(stops, canvas, 'contextmenu', (e) => e.preventDefault());
            listen(stops, canvas, 'dragover drop', (e) => { // the browser would open it in place of the app
                e.dataTransfer.dropEffect = 'none';
                e.preventDefault();
            });
            listen(stops, canvas, 'wheel', (e) => {
                const unit = e.deltaMode === 1 ? 100 / 3 : e.deltaMode === 2 ? 800 : 1; // lines, pages or pixels. three lines or 100 pixels are a notch
                const notches = e.wheelDeltaY / 120, to_side = e.wheelDeltaX / 120;
                const wheel = e.deltaMode !== 0 || e.wheelDelta && Number.isInteger(notches) && Number.isInteger(to_side) && Math.abs(e.deltaY || e.deltaX) >= 50;
                if (!e.ctrlKey) { // that's the page's zoom, and two fingers pinching
                    mouse(e); // it may be the first thing that's heard of it
                    wheel ? _miraui_wheel(id, -e.deltaY * unit / 100, -e.deltaX * unit / 100, false) : _miraui_wheel(id, -e.deltaY * miraui.ratio, -e.deltaX * miraui.ratio, true);
                    e.preventDefault();
                    wake();
                }
            }, { passive: false });

            const focused = (now) => {
                if (now === window.focused)
                    return;
                _miraui_focused(id, window.focused = now);
                wake();
            };
            listen(stops, canvas, 'focus', () => miraui.focus(described));
            listen(stops, described, 'focusin', () => focused(true));
            listen(stops, described, 'focusout', () => setTimeout(() => { // it may only go from one element to the other
                if (miraui.windows.includes(window) && !miraui.has_keyboard(window))
                    focused(false);
            }));
            listen(stops, described, 'keyup', (e) => miraui.key_up(window, e));
            listen(stops, described, 'paste', (e) => {
                e.preventDefault();
                miraui.pastes_files?.(e.clipboardData);
                miraui.say(_miraui_pasted, id, e.clipboardData.getData('text/plain'));
                wake();
            });
            listen(stops, described, 'copy cut', (e) => {
                if (miraui.copies !== null)
                    e.clipboardData.setData('text/plain', miraui.copies);
                e.preventDefault();
            });

            // what screen readers and the like do with the elements
            listen(stops, described, 'click', ({ target: { thing } }) => {
                if (thing) {
                    _miraui_used(id, thing, 0);
                    turn();
                }
            });
            listen(stops, described, 'focusin', ({ target: { thing } }) => {
                if (thing && !miraui.by_app) {
                    _miraui_used(id, thing, 1);
                    wake();
                }
            });
            listen(stops, described, 'keydown', (e) => {
                const { thing } = e.target, how = { ArrowUp: 2, ArrowRight: 2, ArrowDown: 3, ArrowLeft: 3 }[e.key];
                if (thing && thing !== window.keyboard && how) { // they make one up for a slider that hasn't the keyboard
                    _miraui_used(id, thing, how);
                    wake();
                }
                else
                    miraui.key_down(window, e);
            });
            listen(stops, document, 'selectionchange', () => {
                const { text, filled, composing } = window;
                if (document.activeElement !== text || !text.thing || miraui.touched || composing || text.value !== filled.words || text.selectionStart === filled.from && text.selectionEnd === filled.to)
                    return;
                const { selectionStart: from, selectionEnd: to } = text, bytes = (end) => lengthBytesUTF8(filled.words.slice(0, end));
                Object.assign(filled, { from, to });
                _miraui_selected(id, bytes(from), bytes(to));
                wake();
            });

            listen(stops, described, 'beforeinput', (e) => { // from a phone's keyboard, others say keydown
                const key = { deleteContentBackward: 8, insertLineBreak: 13, insertParagraph: 13 }[e.inputType];
                if (!key || window.composing || e.target !== window.text)
                    return;
                e.preventDefault();
                _miraui_key(id, key, true);
                _miraui_key(id, key, false);
                wake();
            });
            listen(stops, described, 'input', (e) => {
                if (e.target !== window.text) // a program that types for somebody
                    miraui.say((id, words) => _miraui_given_text(id, e.target.thing, words), id, e.target.value);
                else if (!e.isComposing && !window.composing)
                    miraui.take_text(window);
                wake();
            });
            listen(stops, described, 'compositionstart', () => { window.composing = true; });
            listen(stops, described, 'compositionupdate', (e) => { miraui.say(_miraui_composing, id, e.data || ''); wake(); });
            listen(stops, described, 'compositionend', () => {
                window.composing = false;
                miraui.say(_miraui_composing, id, '');
                miraui.take_text(window);
                wake();
            });
        },
    },

    miraui_open_page__deps: ['$miraui'],
    miraui_open_page: () => {
        miraui.mac = /Mac|iPhone|iPad/.test(navigator.platform);
        miraui.add(0, Module['canvas'], true);
        const { own, canvas, described } = miraui.of(0), { listen, stops, wake } = miraui;
        listen(stops, canvas, 'webglcontextlost', (e) => { // without this it would never come back
            e.preventDefault();
            miraui.lost = true;
        });
        listen(stops, canvas, 'webglcontextrestored', () => {
            miraui.lost = false;
            _miraui_restored();
            wake();
        });
        listen(stops, window, 'resize', miraui.resized);
        listen(stops, window, 'beforeunload', (e) => { if (_miraui_stays()) e.preventDefault(); }); // the browser asks the user then
        listen(stops, window, 'pagehide', () => _miraui_leaves());
        listen(stops, document, 'visibilitychange', wake);
        listen(stops, document, 'fullscreenchange', () => {
            for (const window of miraui.windows)
                _miraui_fullscreen_is(window.id, document.fullscreenElement === miraui.fills_screen(window));
            miraui.resized();
        });
        if (!own) {
            listen(stops, window, 'scroll', miraui.measure, { capture: true, passive: true }); // the canvas goes along
            const observer = new ResizeObserver(miraui.resized);
            observer.observe(canvas);
            stops.push(() => observer.disconnect());
        }
        const wishes = ['(prefers-reduced-motion: reduce)', '(prefers-contrast: more)'].map((query) => matchMedia(query));
        const wished = () => { _miraui_preferences(...wishes.map((wish) => wish.matches)); wake(); };
        for (const wish of wishes)
            listen(stops, wish, 'change', wished);
        wished();
        miraui.measure();
        miraui.alone = own ? ![...document.body.children].some((element) => ![canvas, described].includes(element) && element.getClientRects().length) // something that shows
            : canvas.clientWidth >= innerWidth && canvas.clientHeight >= innerHeight;
        return own;
    },
    miraui_start: () => {
        if (miraui.alone && (window === window.parent || document.hasFocus())) // in a frame of another page that one keeps the keyboard until there's a click
            miraui.focus(miraui.of(0).described);
        miraui.turn();
    },
    miraui_start__deps: ['$miraui'],
    miraui_close_page__deps: ['$miraui'],
    miraui_close_page: () => {
        miraui.stop_waiting();
        for (const stop of miraui.stops.splice(0))
            stop();
        for (const window of miraui.windows)
            miraui.remove(window);
    },
    miraui_open_window__deps: ['$miraui'],
    miraui_open_window: (id, apart) => miraui.add(id, null, apart),
    miraui_close_window__deps: ['$miraui'],
    miraui_close_window: (id) => {
        const window = miraui.of(id), had_keyboard = window && miraui.has_keyboard(window);
        if (window)
            miraui.remove(window);
        if (had_keyboard && miraui.windows.length)
            miraui.focus(miraui.windows.at(-1).described);
    },
    miraui_wake__deps: ['$miraui'],
    miraui_wake: () => miraui.wake(),

    miraui_place__deps: ['$miraui'],
    miraui_place: (id, x, y, width, height) => {
        const { canvas, described } = miraui.of(id), { ratio } = miraui;
        for (const { style } of [canvas, described])
            Object.assign(style, { left: x / ratio + 'px', top: y / ratio + 'px', width: width / ratio + 'px', height: height / ratio + 'px' });
    },
    miraui_show__deps: ['$miraui'],
    miraui_show: (id, shown) => {
        const { canvas, described } = miraui.of(id);
        canvas.style.display = described.style.display = shown ? '' : 'none';
    },
    miraui_focus__deps: ['$miraui'],
    miraui_focus: (id) => {
        const window = miraui.of(id);
        miraui.raise(window);
        if (!miraui.has_keyboard(window))
            miraui.focus(window.described);
    },
    miraui_fullscreen__deps: ['$miraui'],
    miraui_fullscreen: (id, on) => { on ? miraui.fills_screen(miraui.of(id)).requestFullscreen?.().catch(() => {}) : document.exitFullscreen?.().catch(() => {}); },
    miraui_blurs__deps: ['$miraui'],
    miraui_blurs: () => miraui.of(0).own && CSS.supports('backdrop-filter', 'blur(1px)') && getComputedStyle(document.body).backgroundImage !== 'none', // there's something behind the window
    miraui_blur__deps: ['$miraui'],
    miraui_blur: (id, radius, rounding) => {
        const { ratio } = miraui;
        Object.assign(miraui.of(id).canvas.style, { backdropFilter: radius > 0 ? `blur(${radius / ratio}px)` : '', borderRadius: rounding / ratio + 'px' });
    },
    miraui_set_cursor__deps: ['$miraui'],
    miraui_set_cursor: (id, name) => { miraui.of(id).canvas.style.cursor = UTF8ToString(name); },
    miraui_set_title__deps: ['$miraui'],
    miraui_set_title: (title) => {
        if (miraui.alone)
            document.title = UTF8ToString(title);
    },
    miraui_preview__deps: ['$miraui'],
    miraui_preview: (id, x, y, width, height, border_size, rounding, fill, border, opacity) => { // where the window goes when it's let go, under it
        const window = miraui.of(id), { ratio } = miraui;
        if (opacity <= 0) {
            window.preview?.remove();
            window.preview = null;
            return;
        }
        if (!window.preview) {
            window.preview = document.createElement('div');
            window.canvas.before(window.preview);
        }
        Object.assign(window.preview.style, { position: 'fixed', zIndex: window.canvas.style.zIndex - 1, boxSizing: 'border-box', left: x / ratio + 'px', top: y / ratio + 'px', width: width / ratio + 'px', height: height / ratio + 'px',
            opacity, background: UTF8ToString(fill), border: `${border_size / ratio}px solid ${UTF8ToString(border)}`, borderRadius: rounding / ratio + 'px' });
    },

    miraui_take_text__deps: ['$miraui'],
    miraui_take_text: (id, takes, box, x, y, width, height) => {
        const window = miraui.of(id);
        Object.assign(window, { takes_text: takes, text_at: [x, y, width, height] });
        miraui.place_text(window);
        if (miraui.touched) { // a phone's keyboard only comes up right now. otherwise readers are told first what gets it, see readers_web.cpp
            miraui.types_into(window, takes ? box : 0);
            miraui.place_keyboard(window);
        }
    },
    miraui_drop_composition__deps: ['$miraui'],
    miraui_drop_composition: (id) => { // there's no other way to tell the input method
        const window = miraui.of(id);
        if (!window.composing)
            return;
        window.composing = false;
        miraui.fill(window);
        window.text.blur();
        miraui.focus(window.text);
    },
    miraui_copy__deps: ['$miraui'],
    miraui_copy: (id, utf8) => {
        const copied = miraui.copies = UTF8ToString(utf8), window = miraui.of(id);
        const older = () => { // the page isn't allowed to, or the browser is from before there was the other one
            const { spare } = window, had = document.activeElement;
            miraui.copies = copied;
            spare.value = ' ';
            miraui.focus(spare);
            spare.select();
            document.execCommand('copy');
            if (had)
                miraui.focus(had);
            miraui.fill(window);
            miraui.copies = null;
        };
        navigator.clipboard?.writeText ? navigator.clipboard.writeText(copied).catch(older) : older();
    },
    miraui_open_link__deps: ['$miraui'],
    miraui_open_link: (address) => { Object.assign(document.createElement('a'), { href: UTF8ToString(address), target: '_blank', rel: 'noopener' }).click(); },

    // files. a page can't reach the user's, it only gets to read the ones that they give to it. and what it writes is in its own memory
    $miraui_files__deps: ['$miraui', '$FS'],
    $miraui_files: {
        picks: 0,
        saved: [], // where the app was told to write something to. once it did that goes to the user

        safe(name) { return name.replace(/[\n\0]/g, '_'); },
        async picked(folder, files) { // copies them, returns their paths
            const paths = [];
            for (const file of files) {
                const path = folder + miraui_files.safe(file.webkitRelativePath || file.name);
                try {
                    const bytes = new Uint8Array(await file.arrayBuffer());
                    FS.mkdirTree(path.slice(0, path.lastIndexOf('/')));
                    FS.writeFile(path, bytes);
                    paths.push(path);
                } catch (e) { err(`[files] ${file.name} can't be read: ${e.message}`); }
            }
            return paths;
        },
        async place_for(folder, name) { // where it can write to. null when the user doesn't want it after all
            let handle = null; // of the user's file, when the browser has a window to pick one. otherwise it's a download
            try {
                handle = await globalThis.showSaveFilePicker?.({ suggestedName: name });
            } catch (e) {
                if (e.name === 'AbortError')
                    return null;
            }
            const path = folder + miraui_files.safe(handle?.name || name);
            FS.mkdirTree(folder);
            miraui_files.saved = [...miraui_files.saved.slice(-50), { path, handle, time: 0, sent: true }];
            miraui.after_frame = miraui_files.look;
            return path;
        },
        written(path) { // when, 0 if it never was
            try { return +FS.stat(path).mtime; } catch { return 0; }
        },
        look() { // after a frame. what stayed the same for one is complete
            for (const file of miraui_files.saved) {
                const time = miraui_files.written(file.path);
                if (time && time !== file.time)
                    Object.assign(file, { time, sent: false });
                else if (!file.sent) {
                    file.sent = true;
                    miraui_files.send(file);
                }
            }
        },
        async send({ path, handle }) {
            const bytes = FS.readFile(path);
            if (!handle)
                return miraui_files.download(path, bytes);
            try {
                const to = await handle.createWritable();
                await to.write(bytes);
                await to.close();
            } catch {
                miraui_files.download(path, bytes);
            }
        },
        download(path, bytes) {
            const link = document.createElement('a');
            link.href = URL.createObjectURL(new Blob([bytes]));
            link.download = path.slice(path.lastIndexOf('/') + 1);
            link.click();
            setTimeout(() => URL.revokeObjectURL(link.href), 60000);
        },
    },
    miraui_pick_files__deps: ['$miraui', '$miraui_files', 'miraui_picked'],
    miraui_pick_files: (pick, what, several, endings, name) => {
        const input = document.createElement('input'), folder = `/picked/${++miraui_files.picks}/`; // the next one can have the same name
        const answer = (paths) => {
            input.remove();
            miraui.say(_miraui_picked, pick, paths.join('\n'));
        };
        if (navigator.userActivation && !navigator.userActivation.isActive) // the browser wouldn't do anything, it only does after a click or a key
            return answer([]);
        if (what === 2)
            return miraui_files.place_for(folder, UTF8ToString(name)).then((path) => answer(path ? [path] : []));
        Object.assign(input, { type: 'file', multiple: !!several, accept: UTF8ToString(endings), webkitdirectory: what === 1, hidden: true });
        input.addEventListener('cancel', () => answer([]));
        input.addEventListener('change', async () => {
            const paths = await miraui_files.picked(folder, input.files);
            answer(what === 1 ? paths.slice(0, 1).map((path) => path.split('/', 4).join('/')) : paths); // a folder comes as all the files in it
        });
        document.body.append(input);
        input.click();
    },
    miraui_take_drops__deps: ['$miraui', '$miraui_files', 'miraui_dragged', 'miraui_drag_ends', 'miraui_dropped', 'miraui_pasted_files', 'miraui_room_for', 'miraui_has_them'],
    miraui_take_drops: (id) => {
        const { canvas, stops } = miraui.of(id), { listen, wake } = miraui;
        const give = (f, files, ...where) => { // their names first, what's in them once it's read
            const names = stringToNewUTF8(files.map((file) => miraui_files.safe(file.name) + '\n').join(''));
            const contents = f(...where, names);
            _free(names);
            if (contents)
                Promise.all(files.map(async (file, i) => {
                    const bytes = new Uint8Array(await file.arrayBuffer().catch(() => [])), room = _miraui_room_for(contents, i, bytes.length);
                    HEAPU8.set(bytes, room);
                })).then(() => _miraui_has_them(contents));
        };
        const at = (e) => [Math.round(e.offsetX * miraui.ratio), Math.round(e.offsetY * miraui.ratio)];
        listen(stops, canvas, 'dragover', (e) => { // after the one that says no
            const files = [...e.dataTransfer.items].filter(({ kind }) => kind === 'file');
            const names = stringToNewUTF8(files.map(({ type }) => (type.startsWith('image/') ? 'picture.' + type.slice(6).replace('jpeg', 'jpg').replace(/\+.*/, '') : '') + '\n').join(''));
            if (files.length && _miraui_dragged(id, ...at(e), names))
                e.dataTransfer.dropEffect = 'copy';
            _free(names);
            wake();
        });
        listen(stops, canvas, 'dragleave', () => { _miraui_drag_ends(id); wake(); });
        listen(stops, canvas, 'drop', (e) => {
            const files = [...e.dataTransfer.items].filter((item) => item.kind === 'file' && !item.webkitGetAsEntry?.()?.isDirectory).map((item) => item.getAsFile()).filter(Boolean);
            give(_miraui_dropped, files, id, ...at(e));
            wake();
        });
        miraui.pastes_files = (data) => give((names) => _miraui_pasted_files(names, data.types.includes('text/plain')), [...data.files]);
    },
    miraui_save_file__deps: ['$miraui_files'],
    miraui_save_file: (utf8) => {
        const path = UTF8ToString(utf8);
        if (!miraui_files.saved.some((file) => file.path === path)) // they have that one already
            miraui_files.download(path, FS.readFile(path));
    },
    miraui_keep_file__deps: ['$miraui', '$FS', '$UTF8ToString'],
    miraui_keep_file: (path) => {
        const name = UTF8ToString(path), text = FS.readFile(name, { encoding: 'utf8' });
        try { // not every page is allowed to
            localStorage.setItem(name, text);
            miraui.kept[name] = text;
        } catch {}
    },
    miraui_kept_file__deps: ['$miraui', '$FS', '$UTF8ToString'],
    miraui_kept_file: (path) => {
        const name = UTF8ToString(path);
        try {
            const text = localStorage.getItem(name);
            if (text === null || text === miraui.kept[name])
                return;
            FS.mkdirTree(name.slice(0, name.lastIndexOf('/')));
            FS.writeFile(name, text);
            miraui.kept[name] = text;
        } catch {}
    },
    miraui_say_so__deps: ['$miraui'],
    miraui_say_so: (text) => {
        const said = document.createElement('p');
        said.textContent = UTF8ToString(text);
        Module['canvas'] ? Module['canvas'].replaceWith(said) : document.body.appendChild(said);
    },
    miraui_argument__deps: ['$stringToNewUTF8'],
    miraui_argument: (which) => {
        const all = Module['arguments'] || [], first = all[0] === thisProgram ? 1 : 0; // emscripten puts that in front for main()
        return first + which < all.length ? stringToNewUTF8(all[first + which]) : 0;
    },
    miraui_script__deps: ['$stringToNewUTF8'],
    miraui_script: () => stringToNewUTF8((typeof _scriptName === 'string' ? _scriptName : '').replace(/[?#].*/, '').replace(/.*\//, '')),

    // for screen readers, see readers_web.cpp. thing 0 is the window itself
    miraui_describe: (id, thing, inside, after, about) => { // makes an element for it. the one there is gets other attributes, or another place among the others
        const window = miraui.of(id), { things } = window;
        const [words, ...all] = UTF8ToString(about).split('\x1f'), attributes = new Map(); // a text, then what they're called and what they are, by turns
        for (let i = 0; i < all.length; i += 2)
            attributes.set(all[i], all[i + 1]);
        const is_text = ['textbox', 'spinbutton'].includes(attributes.get('role'));
        let element = things.get(thing);
        if (element && thing && is_text !== (element.type === 'textarea')) {
            _miraui_forget(id, thing);
            element = null;
        }
        if (!element) {
            element = Object.assign(is_text ? miraui.text_field() : document.createElement('div'), { id: `miraui${id}-${thing >>> 0}`, thing });
            things.set(thing, element);
        }

        for (const name of element.told?.keys() || [])
            if (!attributes.has(name))
                element.removeAttribute(name);
        for (const [name, value] of attributes)
            if (element.told?.get(name) !== value)
                element.setAttribute(name, value);
        element.told = attributes;
        if (is_text && element !== window.text && element.value !== words)
            element.value = words;
        if (!is_text && (words ? element.textContent !== words || element.firstElementChild : element.firstChild?.nodeType === 3))
            element.textContent = words;

        const parent = things.get(inside), next = after ? things.get(after).nextSibling : parent.firstChild;
        if (thing && next !== element) {
            const had = element.contains(document.activeElement) ? document.activeElement : null; // that goes when it's moved
            parent.insertBefore(element, next);
            if (had)
                miraui.focus(had);
        }
    },
    miraui_describe__deps: ['$miraui', 'miraui_forget'],
    miraui_describe_place: (id, thing, x, y, width, height) => { // in the one it's in
        const { ratio } = miraui;
        Object.assign(miraui.of(id).things.get(thing).style, { position: 'absolute', left: x / ratio + 'px', top: y / ratio + 'px', width: width / ratio + 'px', height: height / ratio + 'px' });
    },
    miraui_describe_place__deps: ['$miraui'],
    miraui_forget__deps: ['$miraui'],
    miraui_forget: (id, thing) => {
        const { things, described } = miraui.of(id), element = things.get(thing);
        if (element.contains(document.activeElement)) // the window keeps the keyboard
            miraui.focus(described);
        element.remove();
        things.delete(thing);
    },
    miraui_keyboard_on__deps: ['$miraui'],
    miraui_keyboard_on: (id, thing) => { miraui.of(id).keyboard = thing; },
    miraui_place_keyboard__deps: ['$miraui'],
    miraui_place_keyboard: (id) => miraui.place_keyboard(miraui.of(id)),
    miraui_types_in__deps: ['$miraui'],
    miraui_types_in: (id, box, text, from, to, list, row) => { // the text box with the keyboard, 0 when there's none. from and to in bytes, and what's picked in a list under it
        const window = miraui.of(id), letters = (bytes) => bytes ? UTF8ToString(text, bytes).length : 0;
        window.box = { words: box ? UTF8ToString(text) : '', from: letters(Math.min(from, to)), to: letters(Math.max(from, to)), back: to < from };
        if (!box)
            miraui.suggests(window, 0, 0);
        miraui.types_into(window, box);
        miraui.suggests(window, list, row);
    },
    miraui_announce__deps: ['$miraui'],
    miraui_announce: (text, now) => {
        const kind = now ? 'assertive' : 'polite';
        if (!miraui[kind]) {
            const said = miraui[kind] = document.createElement('div');
            said.setAttribute('aria-live', kind);
            Object.assign(said.style, { position: 'fixed', width: '1px', height: '1px', overflow: 'hidden', clipPath: 'inset(50%)' });
            document.body.append(said);
            miraui.stops.push(() => { said.remove(); miraui[kind] = null; });
        }
        miraui[kind].textContent = UTF8ToString(text);
    },

    miraui_create_context__deps: ['$miraui', '$GL'],
    miraui_create_context: (on_page) => {
        const canvas = on_page ? miraui.of(0).canvas : document.createElement('canvas');
        const context = GL.createContext(canvas, { majorVersion: 2, minorVersion: 0, alpha: true, depth: false, stencil: false, antialias: false, premultipliedAlpha: true, preserveDrawingBuffer: false, enableExtensionsByDefault: true });
        miraui.context = context;
        if (context) {
            GL.makeContextCurrent(context);
            miraui.gl = GL.getContext(context).GLctx;
        }
        return context;
    },
    miraui_destroy_context__deps: ['$miraui', '$GL'],
    miraui_destroy_context: () => {
        if (miraui.context)
            GL.deleteContext(miraui.context);
        miraui.context = 0;
        miraui.gl = null;
    },
    miraui_context_lost__deps: ['$miraui'],
    miraui_context_lost: () => miraui.gl.isContextLost(),
    miraui_has_timers__deps: ['$miraui'],
    miraui_has_timers: () => !!miraui.gl.getExtension('EXT_disjoint_timer_query_webgl2'),
    miraui_draws_into_floats__deps: ['$miraui'],
    miraui_draws_into_floats: () => !!(miraui.gl.getExtension('EXT_color_buffer_float') || miraui.gl.getExtension('EXT_color_buffer_half_float')),
    miraui_fit_image__deps: ['$miraui'],
    miraui_fit_image: (id, width, height) => {
        const { canvas } = id ? miraui.of(id) : miraui.gl;
        if (canvas.width !== width || canvas.height !== height) // setting it empties it
            Object.assign(canvas, { width, height });
    },
    miraui_copy_image__deps: ['$miraui'],
    miraui_copy_image: (id, x, y, width, height) => {
        const context = miraui.of(id).canvas.getContext('2d');
        context.clearRect(x, y, width, height);
        context.drawImage(miraui.gl.canvas, 0, 0, width, height, x, y, width, height);
    },

    // the program that compiles shaders, shader_compiler.cpp. what somebody is still typing can make it crash, then there's a new one
    $miraui_compiler__deps: ['$addRunDependency', '$removeRunDependency'],
    $miraui_compiler__postset: () => addAtPreRun("addRunDependency('miraui_compiler'); miraui_compiler.load().catch((e) => { miraui_compiler.missing = String(e.message || e); }).finally(() => removeRunDependency('miraui_compiler'));"),
    $miraui_compiler: {
        program: null,
        missing: '',
        async load() { // before main() runs
            const file = (ending) => locateFile('miraui_shader_compiler' + ending);
            await new Promise((ready, failed) => {
                document.head.append(Object.assign(document.createElement('script'), { src: file('.js'), onload: ready, onerror: () => failed(new Error(`${file('.js')} isn't there`)) }));
            });
            const bytes = await fetch(file('.wasm'));
            if (!bytes.ok)
                throw new Error(`${file('.wasm')} isn't there`);
            miraui_compiler.code = await WebAssembly.compile(await bytes.arrayBuffer());
            await miraui_compiler.start();
        },
        async start() {
            miraui_compiler.program = null;
            miraui_compiler.program = await miraui_shader_compiler({ instantiateWasm: (given, ready) => { WebAssembly.instantiate(miraui_compiler.code, given).then(ready); return {}; } });
        },
        compile(...texts) {
            const { program } = miraui_compiler;
            if (!program)
                return '0' + (miraui_compiler.missing || 'the compiler starts again');
            try {
                const given = texts.map((text) => program.stringToNewUTF8(text)), out = program.UTF8ToString(program._miraui_compile(...given));
                given.forEach((text) => program._free(text));
                return out;
            }
            catch {
                miraui_compiler.start();
                return "0the compiler can't cope with this";
            }
        },
    },
    miraui_compile_shader__deps: ['$miraui_compiler', '$stringToNewUTF8', '$UTF8ToString'],
    miraui_compile_shader: (...texts) => stringToNewUTF8(miraui_compiler.compile(...texts.map((text) => UTF8ToString(text)))),
};

addToLibrary(library);
