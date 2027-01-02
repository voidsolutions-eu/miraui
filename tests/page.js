// uses page.cpp's app the way a user of a browser does, for what only happens in a real page: node page.js <miraui_page_checks.js>
// it's a browser of its own that nobody sees, told what to do through chrome's devtools protocol
const fs = require('node:fs'), os = require('node:os'), path = require('node:path');
const { open_browser, serve } = require('../cmake/app/run_in_browser.js');

const program = path.resolve(process.argv[2]), folder = fs.mkdtempSync(path.join(os.tmpdir(), 'miraui-page-'));
let broken = 0;
const report = (ok, what) => { console.log(`${ok ? 'ok      ' : 'BROKEN  '} ${what}`); broken += !ok; };
const later = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
async function until(f, seconds = 10) { // false when it never is
    for (const end = performance.now() + seconds * 1000; performance.now() < end; await later(20))
        if (await f())
            return true;
    return false;
}

// what the pages are, by their address
const script_for = (module) => `<script>var Module = { postRun() { window.runs = true; }, ${module} };</script><script src="/${path.basename(program)}"></script>`;
const pages = {
    '/': `<!doctype html><title>Loading</title><style>html, body, canvas { margin: 0; width: 100%; height: 100%; display: block }</style><canvas id="app"></canvas>${script_for('canvas: app')}`,
    '/window': `<!doctype html><title>A page</title><style>body { margin: 0; height: 2000px; background: linear-gradient(red, blue) }</style><button onclick="window.pressed = true" style="position: absolute; left: 10px; top: 10px; width: 80px; height: 30px">Page</button>${script_for('')}`,
    '/part': `<!doctype html><title>A page</title><style>body { margin: 0; height: 3000px } canvas { position: absolute; left: 100px; top: 300px; width: 640px; height: 420px }</style><input id="own" autofocus><canvas id="app"></canvas>${script_for('canvas: app')}`,
    '/frame': `<!doctype html><title>A page</title><style>iframe { position: fixed; inset: 0; width: 100%; height: 100%; border: 0 } input { position: fixed; right: 0; bottom: 0 }</style><iframe src="/"></iframe><input id="own" autofocus><script>Object.defineProperties(window, { Module: { get: () => frames[0].Module }, runs: { get: () => frames[0].runs } })</script>`,
    '/made': fs.readFileSync(path.join(__dirname, '../cmake/app/page.html.in'), 'utf8').replace('@head@', '').replace(/\$<[^>]*>/, `/${path.basename(program)}`), // miraui_app()'s
    '/without': `<!doctype html><title>A page</title><canvas id="app"></canvas>${script_for("canvas: app, locateFile: (name) => (name.startsWith('miraui_shader') ? '/nowhere/' : '/') + name")}`,
    '/elsewhere': '<!doctype html><title>Elsewhere</title>',
};

// the browser's answers, and what it tells by itself
function connect(address) {
    const socket = new WebSocket(address), waiting = new Map(), listeners = new Set();
    let count = 0;
    socket.onmessage = ({ data }) => {
        const message = JSON.parse(data), asked = waiting.get(message.id);
        waiting.delete(message.id);
        if (asked)
            message.error ? asked.reject(new Error(`${asked.method}: ${message.error.message}`)) : asked.resolve(message.result);
        else
            for (const listener of listeners)
                listener(message);
    };
    const send = (method, params = {}, sessionId = undefined) => new Promise((resolve, reject) => {
        waiting.set(++count, { resolve, reject, method });
        socket.send(JSON.stringify({ id: count, method, params, sessionId }));
    });
    return new Promise((ready) => { socket.onopen = () => ready({ send, listeners, close: () => socket.close() }); });
}

// a page of it, and the user in front of it
async function open_page(browser, address, { width = 1000, height = 640, ratio = 1, before = '' } = {}) {
    const { targetId } = await browser.send('Target.createTarget', { url: 'about:blank' });
    const { sessionId } = await browser.send('Target.attachToTarget', { targetId, flatten: true });
    const send = (method, params) => browser.send(method, params, sessionId);
    const page = {
        send,
        complaints: [],
        ratio,
        async run(code) { // in the page
            const { result, exceptionDetails } = await send('Runtime.evaluate', { expression: code, returnByValue: true, awaitPromise: true });
            if (exceptionDetails)
                throw new Error(exceptionDetails.exception?.description || exceptionDetails.text);
            return result.value;
        },
        fact: (what) => page.run(`Module.ccall('fact', 'string', ['string'], [${JSON.stringify(what)}])`),
        tell: (what, value) => page.run(`Module.ccall('tell', null, ['string', 'string'], ${JSON.stringify([what, value])})`),
        async is(what, value) {
            let now = '';
            const ok = await until(async () => (now = await page.fact(what)) === String(value));
            if (!ok)
                console.log(`         ${what}: ${JSON.stringify(now)} in place of ${JSON.stringify(String(value))}`);
            return ok;
        },
        async place(name) { // of a widget, in css' pixels
            let place = '';
            await until(async () => place = await page.fact(`at ${name}`));
            return JSON.parse(place).map((number) => number / page.ratio);
        },
        async middle(name) {
            const [x, y, w, h] = await page.place(name);
            return [x + w / 2, y + h / 2];
        },
        mouse: (type, x, y, more = {}) => send('Input.dispatchMouseEvent', { type, x, y, ...more }),
        async press(x, y, button = 'left', clickCount = 1) {
            await page.mouse('mouseMoved', x, y);
            await page.mouse('mousePressed', x, y, { button, buttons: button === 'left' ? 1 : 2, clickCount });
            await page.mouse('mouseReleased', x, y, { button, clickCount });
        },
        async click(name, button) { await page.press(...await page.middle(name), button); },
        async drag(from, to) {
            await page.mouse('mouseMoved', ...from);
            await page.mouse('mousePressed', ...from, { button: 'left', buttons: 1, clickCount: 1 });
            for (let i = 1; i <= 8; i++)
                await page.mouse('mouseMoved', from[0] + (to[0] - from[0]) * i / 8, from[1] + (to[1] - from[1]) * i / 8, { button: 'left', buttons: 1 });
            await page.is('mouse', `[${to.map((number) => Math.round(number * page.ratio)).join(', ')}]`); // a window stays where it was in the last frame before it's let go
            await page.mouse('mouseReleased', ...to, { button: 'left', clickCount: 1 });
        },
        async key(key, code, modifiers = 0) { // ctrl is 2, shift 8
            const is_letter = [...key].length === 1, what = { key, code: is_letter ? `Key${key.toUpperCase()}` : key, windowsVirtualKeyCode: code, modifiers };
            await send('Input.dispatchKeyEvent', is_letter && !modifiers ? { type: 'keyDown', ...what, text: key } : { type: 'rawKeyDown', ...what });
            await send('Input.dispatchKeyEvent', { type: 'keyUp', ...what, modifiers: 0 }); // ctrl goes first. nobody says so, nor when it came
        },
        async type(text) {
            for (const letter of text)
                await page.key(letter, letter.toUpperCase().charCodeAt(0));
        },
        touch: (type, [x, y] = [], timestamp = Date.now() / 1000) => send('Input.dispatchTouchEvent', { type, touchPoints: x === undefined ? [] : [{ x, y }], timestamp }),
        async size(width, height, ratio = 1) {
            page.ratio = ratio;
            await send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: ratio, mobile: false });
        },
        async picture(x, y, width, height) { // what's on the screen there, as its pixels
            const { data } = await send('Page.captureScreenshot', { format: 'png', clip: { x, y, width, height, scale: 1 } });
            return page.run(`(async () => {
                const image = await createImageBitmap(await (await fetch('data:image/png;base64,${data}')).blob());
                const context = new OffscreenCanvas(image.width, image.height).getContext('2d');
                context.drawImage(image, 0, 0);
                return [...context.getImageData(0, 0, image.width, image.height).data].join();
            })()`);
        },
        async load(address) {
            await send('Page.navigate', { url: address });
            await until(async () => await page.run('window.runs === true').catch(() => false) && await page.fact('frames') > 3, 30);
        },
        close: () => browser.send('Target.closeTarget', { targetId }),
    };
    browser.listeners.add(({ method, params, sessionId: from }) => {
        if (from === sessionId && method === 'Runtime.exceptionThrown')
            page.complaints.push(params.exceptionDetails.exception?.description || params.exceptionDetails.text);
    });
    await send('Page.enable');
    await send('Runtime.enable');
    await page.size(width, height, ratio);
    await send('Page.bringToFront');
    if (before)
        await send('Page.addScriptToEvaluateOnNewDocument', { source: before });
    await page.load(address);
    return page;
}

async function in_a_page_of_its_own(browser, server) {
    const page = await open_page(browser, `${server}/`, { before: 'delete window.showSaveFilePicker' });
    const text_is = (text, what) => page.is('text', text).then((ok) => report(ok, what));
    report(await page.run('document.title') === "The page's checks", 'the page has the title of the app');
    report(await page.is('window', '[0, 0, 1000, 640]'), 'the app fills it');
    report(await page.is('keyboard', 'yes'), 'and has the keyboard');

    await page.click('Press');
    report(await page.is('clicks', 1), 'a click presses a button');
    await page.click('Press', 'right');
    await page.click('From a menu');
    report(await page.is('from the menu', 1), 'the right button opens a menu');
    const [x, y, width, height] = await page.place('Volume');
    await page.drag([x + width / 2, y + height - 4], [x + width + 40, y + height + 60]);
    report(await page.is('volume', 100), 'what is held goes along with the mouse, also next to it');
    const lines = await page.middle('Lines');
    await page.mouse('mouseWheel', ...lines, { deltaX: 0, deltaY: 7 });
    report(await page.is('scrolled', 7), 'fingers on a touchpad scroll by as much as they move');
    await page.mouse('mouseWheel', ...lines, { deltaX: 0, deltaY: 100 });
    report(await until(async () => await page.fact('scrolled') > 50), 'a notch of the wheel by a few lines');

    await page.click('Text');
    await page.type('abc');
    await text_is('abc', 'keys type letters');
    await page.key('Backspace', 8);
    await page.key('Home', 36);
    await page.type('x');
    await text_is('xab', 'others do what they do elsewhere');
    await page.key('a', 65, 2);
    await page.key('x', 88, 2);
    report(await page.is('text', '') && await page.run('navigator.clipboard.readText()') === 'xab', 'what is cut out is in the clipboard');
    await page.run(`navigator.clipboard.writeText('from there')`);
    await page.key('v', 86, 2);
    await text_is('from there', 'what was copied in another program is pasted');
    await page.key('a', 65, 2);
    await page.send('Input.imeSetComposition', { text: 'ni', selectionStart: 2, selectionEnd: 2 });
    report(await page.is('composing', 'ni'), 'what an input method puts together shows');
    await page.send('Input.insertText', { text: '\u4f60' });
    report(await page.is('composing', '') && await page.is('text', '\u4f60'), 'and is typed once that is done');
    await page.key('Tab', 9);
    await page.type('kept');
    report(await page.is('kept', 'kept'), 'tab goes to the next widget and stays in the app');

    report(await until(async () => {
        const before = +await page.fact('frames');
        await later(500);
        return +await page.fact('frames') - before < 10;
    }), 'when nothing happens it rests');

    await page.size(700, 500, 2);
    report(await page.is('window', '[0, 0, 1400, 1000]') && await page.is('scale', 200) && await page.run('app.width') === 1400, 'it follows the size of the page, and its zoom');
    await page.click('Press');
    report(await page.is('clicks', 2), 'the mouse is right there too');
    await page.size(400, 480);
    report(await page.is('scale', 80) && await page.is('window', '[0, 0, 400, 480]'), 'everything is smaller in a page that is smaller than the app can be');
    await page.click('Press');
    report(await page.is('clicks', 3), 'and it all works');
    await page.size(1000, 640);
    await page.is('window', '[0, 0, 1000, 640]');
    for (const [wish, now] of [['reduce', 'yes'], ['no-preference', 'no']]) {
        await page.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-reduced-motion', value: wish }] });
        report(await page.is('less motion', now), now === 'yes' ? 'less motion when that is what the user wants' : 'more again');
    }
    await page.click('Full screen');
    report(await page.is('state', 2) && await page.run('document.fullscreenElement === document.documentElement'), 'full screen is all of the page, other windows of it still show');
    await page.click('Full screen');
    report(await page.is('state', 3) && await page.run('!document.fullscreenElement'), 'and back');

    await page.tell('address', server);
    let opened;
    const hears = ({ method, params }) => { if (method === 'Target.targetCreated' && params.targetInfo.type === 'page') opened = params.targetInfo; };
    browser.listeners.add(hears);
    await browser.send('Target.setDiscoverTargets', { discover: true });
    opened = undefined; // it began with those that were there
    await page.click('A link');
    report(await until(() => opened), 'a link opens next to it');
    browser.listeners.delete(hears);
    await browser.send('Target.closeTarget', { targetId: opened.targetId });
    await page.send('Page.bringToFront');
    await page.close();
}

async function files(browser, server) {
    const page = await open_page(browser, `${server}/`, { before: 'delete window.showSaveFilePicker' }), [png, jpg] = ['a.png', 'b.jpg'].map((name) => path.join(folder, name));
    const asked = new Promise((opens) => browser.listeners.add(({ method, params }) => { if (method === 'Page.fileChooserOpened') opens(params); }));
    await page.send('Page.setInterceptFileChooserDialog', { enabled: true });
    await page.click('Open');
    const { mode, backendNodeId } = await asked;
    await page.send('DOM.setFileInputFiles', { files: [png, jpg], backendNodeId });
    report(mode === 'selectMultiple' && await page.is('picked', 'a.png 13 b.jpg 11 '), 'files that were picked can be read');

    const [x, y] = await page.middle('Files'), data = { items: [], files: [png], dragOperationsMask: 1 };
    for (const type of ['dragEnter', 'dragOver', 'drop'])
        await page.send('Input.dispatchDragEvent', { type, x, y, data });
    report(await page.is('came', 'a.png 13'), 'so can those that are dropped');
    await page.run(`new OffscreenCanvas(4, 4).getContext('2d').canvas.convertToBlob().then((picture) => navigator.clipboard.write([new ClipboardItem({ 'image/png': picture })]))`);
    await page.key('v', 86, 2);
    report(await until(async () => /^image\.png \d\d+$/.test(await page.fact('came'))), 'a picture that was copied is pasted');

    await browser.send('Browser.setDownloadBehavior', { behavior: 'allow', downloadPath: folder });
    const saved = (name, text) => until(() => fs.existsSync(path.join(folder, name)) && fs.readFileSync(path.join(folder, name), 'utf8') === text);
    await page.tell('to write', 'some words');
    await page.click('Save');
    report(await saved('words.txt', 'some words'), 'what is saved is downloaded');
    await page.tell('to write', 'others');
    await page.click('Press'); // a browser only lets one go without the user doing anything
    report(await saved('words.txt', 'others'), 'and once more when it changes');
    await page.close();
}

async function again(browser, server) {
    const page = await open_page(browser, `${server}/`);
    await page.click('Kept');
    await page.key('a', 65, 2);
    await page.type('for later');
    await page.is('kept', 'for later');

    let asked = 0;
    browser.listeners.add(({ method }) => {
        if (method === 'Page.javascriptDialogOpening')
            page.send('Page.handleJavaScriptDialog', { accept: !++asked });
    });
    const unsaved = async (value) => { // and the app knows
        const frames = +await page.fact('frames');
        await page.tell('unsaved', value);
        await until(async () => await page.fact('frames') > frames + 1);
    };
    await unsaved('yes');
    await page.send('Page.navigate', { url: `${server}/elsewhere` });
    report(asked === 1 && await page.is('kept', 'for later'), 'the browser asks before the page is left with something that would be lost');
    await unsaved('no');
    await page.load(`${server}/`);
    report(asked === 1 && await page.is('kept', 'for later'), 'what is kept is there at the next visit');

    await page.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-reduced-motion', value: 'reduce' }] }); // the background stands still then
    const looks = () => page.picture(0, 0, 1000, 640);
    let before = '';
    await until(async () => before === (before = await looks()));
    await page.run(`window.taken = app.getContext('webgl2').getExtension('WEBGL_lose_context'); taken.loseContext()`);
    report(await until(() => page.run(`app.getContext('webgl2').isContextLost()`)) && await looks() !== before, 'the browser can take the graphics card away');
    await page.run('taken.restoreContext()');
    report(await until(async () => await looks() === before), 'once it is back the app looks like before');
    await page.click('Press');
    report(await page.is('clicks', 1) && !page.complaints.length, `and goes on${page.complaints.map((text) => '\n' + text).join('')}`);
    await page.close();
}

async function in_the_page_of_an_app(browser, server) { // it has a word for when something is wrong
    const page = await open_page(browser, `${server}/made`, { before: 'addEventListener("DOMContentLoaded", () => { const { postRun } = Module; Module.postRun = () => { postRun(); window.runs = true; }; })' });
    const word = () => page.run(`word.isConnected && word.textContent`);
    report(await word() === false && await page.is('window', '[0, 0, 1000, 640]'), 'the page that an app gets shows nothing but the app');
    await page.run(`window.taken = canvas.getContext('webgl2').getExtension('WEBGL_lose_context'); taken.loseContext()`);
    report(await until(async () => `${await word()}`.includes('stopped')), 'when the graphics card stays away it says what to do');
    await page.run('taken.restoreContext()');
    await page.click('Press');
    report(await until(async () => await word() === false) && await page.is('clicks', 1), 'unless it comes back');
    await page.close();
}

async function with_a_screen_reader(browser, server) { // it gets what the browser knows, and does what it can do with an element
    const page = await open_page(browser, `${server}/`);
    await page.send('Accessibility.enable');
    const all = async () => (await page.send('Accessibility.getFullAXTree')).nodes.filter((node) => !node.ignored).map((node) => ({ node: node.backendDOMNodeId, role: node.role.value, name: node.name?.value, value: node.value?.value,
        ...Object.fromEntries((node.properties || []).map(({ name, value }) => [name, value.value])) }));
    async function finds(role, name, about = {}) { // what's told about it, null when it never says that
        let found = null;
        const fits = (one) => one.role === role && one.name === name && Object.entries(about).every(([what, value]) => one[what] === value);
        const ok = await until(async () => found = (await all()).find(fits), 3);
        if (!ok)
            console.log(`         no ${role} ${name} ${JSON.stringify(about)}, but ${JSON.stringify((await all()).filter((one) => one.name === name))}`);
        return ok ? found : null;
    }
    const on = (name, code) => page.run(`{ const element = document.querySelector('[aria-label=${JSON.stringify(name)}]'); ${code} }`);

    const button = await finds('button', 'Press');
    report(await finds('group', 'Things') && button && await finds('slider', 'Volume', { value: 50, valuemin: 0, valuemax: 100 }) && await finds('textbox', 'Text', { multiline: false }) && await finds('StaticText', 'Files go here'), 'they find the widgets, and what they are');
    const { model } = await page.send('DOM.getBoxModel', { backendNodeId: button.node }), [x, y, width, height] = await page.place('Press');
    report(`${model.border.slice(0, 2)} ${model.width} ${model.height}` === `${x},${y} ${width} ${height}`, 'in the places where they are');
    await on('Press', 'element.click()');
    report(await page.is('clicks', 1) && await until(() => page.run(`[...document.querySelectorAll('[aria-live]')].some((element) => element.textContent === 'It was pressed')`)), 'what they press is pressed, and what the app says they say');

    await page.click('Press');
    for (let i = 0; i < 2; i++) // the first one only shows where it is
        await page.key('Tab', 9);
    report(await finds('slider', 'Volume', { focused: true }), 'they know where the keyboard is');
    await page.key('ArrowRight', 39);
    report(await page.is('volume', 51) && await finds('slider', 'Volume', { value: 51 }), 'and what it does there');
    await on('Text', 'element.focus()');
    await page.is('types into it', 'yes');
    await page.type('abc');
    report(await page.is('text', 'abc') && await finds('textbox', 'Text', { value: 'abc', focused: true }), 'it goes where they put it');
    await on('Volume', `for (const kind of ['keydown', 'keyup']) element.dispatchEvent(new KeyboardEvent(kind, { key: 'ArrowLeft', bubbles: true }))`);
    report(await page.is('volume', 50) && await finds('textbox', 'Text', { focused: true }), 'a slider they move does not need it');

    await on('Text', 'element.setSelectionRange(1, 2)');
    await until(async () => await page.fact('selected') === 'b');
    await page.type('x');
    report(await page.is('text', 'axc') && await finds('textbox', 'Text', { value: 'axc' }), 'so does the cursor in a text');
    await on('Text', `element.setRangeText('other', 0, 3, 'end'); element.dispatchEvent(new InputEvent('input', { bubbles: true }))`);
    await on('Kept', `element.value = 'given'; element.dispatchEvent(new InputEvent('input', { bubbles: true }))`);
    report(await page.is('text', 'other') && await page.is('kept', 'given'), 'other programs can type');

    await page.click('Press', 'right');
    report(await finds('menuitem', 'From a menu'), 'what opens is there');
    await page.key('Escape', 27);
    report(await until(async () => !(await all()).some((one) => one.role === 'menuitem')) && !page.complaints.length, `and gone with it${page.complaints.map((text) => '\n' + text).join('')}`);
    await page.close();
}

async function with_a_finger(browser, server) {
    const page = await open_page(browser, `${server}/`);
    const tap = async (name, seconds = 0.05, late = 0) => {
        const at = await page.middle(name), now = Date.now() / 1000;
        await page.touch('touchStart', at, now);
        await new Promise((done) => setTimeout(done, late));
        await page.touch('touchEnd', [], now + seconds);
    };
    await tap('Press');
    report(await page.is('clicks', 1), 'a finger presses a button');
    await tap('Press', 0.05, 600);
    report(await page.is('clicks', 2), 'also when the page is busy and hears of it late');
    await tap('Press', 0.6);
    await tap('From a menu');
    report(await page.is('from the menu', 1) && await page.is('clicks', 2), 'one that rests is the right button');
    const [x, y] = await page.middle('Lines');
    const now = Date.now() / 1000; // a slow computer takes longer for these than a finger that rests
    await page.touch('touchStart', [x, y], now);
    for (let i = 1; i <= 8; i++)
        await page.touch('touchMove', [x, y - i * 10], now + i * 0.016);
    report(await until(async () => await page.fact('scrolled') >= 60), 'and scrolls what it is on');
    await page.touch('touchEnd');
    await page.send('Input.synthesizePinchGesture', { x: 300, y: 300, scaleFactor: 2 });
    report(await page.run('visualViewport.scale') > 1.5, 'two of them zoom in');
    await page.send('Input.synthesizePinchGesture', { x: 300, y: 300, scaleFactor: 0.3 });
    await page.run(`for (const now of [true, false]) addEventListener('touchend', () => { window.lifts = now; }, now); // first and last
        document.querySelector('textarea').addEventListener('focus', () => { window.shows = window.lifts; })`);
    await tap('Text');
    report(await until(() => page.run(`document.activeElement.tagName === 'TEXTAREA' && window.shows`)), 'the keyboard of a phone comes up for a text box');
    await page.send('Input.insertText', { text: 'word' });
    await page.is('text', 'word');
    await page.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'Unidentified', windowsVirtualKeyCode: 229, commands: ['deleteBackward'] }); // it doesn't say which key
    report(await page.is('text', 'wor'), 'its keys work');
    await page.send('Input.insertText', { text: 'd,\nand another line' });
    report(await page.is('text', 'word, and another line'), 'and it can type lines at once');
    await page.close();
}

async function in_a_part_of_a_page(browser, server) {
    const page = await open_page(browser, `${server}/part`);
    report(await page.is('window', '[100, 300, 640, 420]') && await page.is('keyboard', 'no') && await page.run('document.activeElement.id') === 'own', 'an app in a part of a page leaves the keyboard to what had it');
    await page.type('own');
    await page.run('scrollTo(0, 200)');
    await page.is('window', '[100, 100, 640, 420]');
    await page.click('Press');
    report(await page.is('clicks', 1) && await page.is('keyboard', 'yes'), 'it follows when the page is scrolled');
    await page.mouse('mouseWheel', ...await page.middle('Lines'), { deltaX: 0, deltaY: 100 });
    report(await until(async () => await page.fact('scrolled') > 50) && await page.run('scrollY') === 200, 'the wheel scrolls in it, not the page around it');
    await page.run('scrollTo(0, 0)');
    await page.press(20, 10);
    await page.key('End', 35);
    await page.type('er');
    report(await page.run('own.value') === 'owner' && await page.is('keyboard', 'no') && await page.fact('text') === '', 'the page gets it back');

    await page.load(`${server}/frame`);
    report(await page.is('keyboard', 'no') && await page.run('document.activeElement.id') === 'own', 'so does one in a frame');
    await page.click('Press');
    report(await page.is('clicks', 1) && await page.is('keyboard', 'yes'), 'until it is clicked');
    await page.close();
}

async function in_front_of_a_page(browser, server) {
    const page = await open_page(browser, `${server}/window`, { before: `window.showSaveFilePicker = async ({ suggestedName }) => (await navigator.storage.getDirectory()).getFileHandle('my ' + suggestedName, { create: true });` });
    const canvases = () => page.run('document.querySelectorAll("canvas").length');
    report(await page.is('window', '[180, 90, 640, 460]') && await page.run('document.title') === 'A page', 'a page without a place for the app has its window in the middle, and keeps its title');
    await page.press(50, 25);
    report(await page.run('window.pressed') === true, 'what the page has next to it can be used');
    await page.drag([400, 100], [340, 130]);
    report(await page.is('window', '[120, 120, 640, 460]'), 'it is moved by its titlebar');
    await page.drag([758, 578], [858, 608]);
    report(await page.is('window', '[120, 120, 740, 490]'), 'and pulled larger at a corner');
    for (const clicks of [1, 2])
        await page.press(300, 130, 'left', clicks);
    report(await page.is('window', '[0, 0, 1000, 640]') && await page.is('state', 1), 'a double click makes it as large as the page');
    await later(500);
    for (const clicks of [1, 2])
        await page.press(300, 10, 'left', clicks);
    report(await page.is('window', '[120, 120, 740, 490]'), 'another one what it was');
    await page.drag([400, 130], [0, 300]);
    report(await page.is('window', '[0, 0, 500, 640]'), 'at the left edge it takes that half');

    await page.click('Another window');
    report(await page.is('keyboard there', 'yes') && await page.is('keyboard', 'no') && await canvases() === 2, 'another window opens with the keyboard');
    const [x, y] = JSON.parse(await page.fact('window there'));
    await page.drag([x + 150, y + 12], [x + 650, y + 62]);
    report(await page.is('window there', `[${x + 500}, ${y + 50}, 300, 260]`), 'it can be moved as well');
    await page.click('Press there');
    await page.click('Text there');
    await page.type('there');
    report(await page.is('clicks there', 1) && await page.is('text there', 'there'), 'the mouse and the keys are its own there');
    await page.click('Text');
    await page.type('here');
    report(await page.is('text', 'here') && await page.is('text there', 'there') && await page.is('keyboard there', 'no'), 'until the first one is clicked');
    await page.click('Close it');
    report(await until(async () => await canvases() === 1), 'its own button closes it');

    await page.tell('to write', 'some words');
    await page.click('Save');
    const saved = (text) => until(() => page.run(`navigator.storage.getDirectory().then((folder) => folder.getFileHandle('my words.txt')).then((handle) => handle.getFile()).then((file) => file.text())`).then((now) => now === text, () => false));
    report(await saved('some words'), 'what is written to a file that was picked is in the one of the user');
    await page.tell('to write', 'others');
    report(await saved('others'), 'also later');

    await page.click('Close');
    report(await until(async () => await canvases() === 0), 'the app ends when its window is closed');
    report(await page.run('pressed = false') === false && !page.complaints.length, `and nothing went wrong in the page${page.complaints.map((text) => '\n' + text).join('')}`);
    await page.close();
}

async function with_a_compiler(browser, server) { // for shaders
    const page = await open_page(browser, `${server}/`);
    let code = 'float4 effect_main(float2 uv, float2 pixel) { return 1.0; }';
    const said = async () => { // about the next one
        await page.tell('shader', code += ' ');
        await page.is('compiled', code);
        return page.fact('what the compiler says');
    };
    report(await said() === "it's fine", 'an app can have shaders compiled');
    await page.run("miraui_compiler.program._miraui_compile = () => { throw new WebAssembly.RuntimeError('unreachable'); }");
    report(await said() === "the compiler can't cope with this", 'one that the compiler crashes with is only a mistake in it');
    report(await until(async () => await said() === "it's fine"), 'and there is a new compiler for the next one');
    await page.load(`${server}/without`);
    report(await said() === "/nowhere/miraui_shader_compiler.js isn't there", "an app whose compiler isn't next to it says so when it needs it");
    await page.close();
}

async function main() {
    fs.writeFileSync(path.join(folder, 'a.png'), 'not a picture');
    fs.writeFileSync(path.join(folder, 'b.jpg'), 'nor is this');
    const server = await serve(path.dirname(program), (what) => pages[what]), started = open_browser('about:blank', ['--remote-debugging-port=0']);
    try {
        const browser = await connect(await new Promise((found, failed) => {
            let said = '';
            started.stderr.on('data', (text) => {
                said += text;
                const address = said.match(/DevTools listening on (ws:\S+)/);
                if (address)
                    found(address[1]);
            });
            started.on('error', failed).on('exit', () => failed(new Error(`the browser ended\n${said}`)));
        }));
        await browser.send('Browser.grantPermissions', { permissions: ['clipboardReadWrite', 'clipboardSanitizedWrite'] });
        for (const test of [in_a_page_of_its_own, files, again, in_the_page_of_an_app, with_a_screen_reader, with_a_finger, in_a_part_of_a_page, in_front_of_a_page, with_a_compiler])
            await test(browser, server.address);
        browser.close();
    } finally {
        await started.close();
        server.close();
    }
}

main().catch((error) => { console.error(error); broken++; }).finally(() => {
    fs.rmSync(folder, { recursive: true, force: true });
    process.exitCode = broken ? 1 : 0;
});
