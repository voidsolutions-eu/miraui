// runs a test that's built for the web, in a browser that nobody sees: node run_in_browser.js <program>.js [its arguments]
// what it prints comes out here, and this ends with the same number. ctest calls it, see miraui_app(). the browser is chrome, chromium or
// edge, or the one that the variable MIRAUI_BROWSER in the environment has the path of
const fs = require('node:fs'), http = require('node:http'), os = require('node:os'), path = require('node:path');
const { spawn } = require('node:child_process');

function find_browser() {
    const everywhere = (names) => (process.env.PATH || '').split(path.delimiter).flatMap((folder) => names.map((name) => path.join(folder, name)));
    const chrome = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', on_windows = ['Google\\Chrome\\Application\\chrome.exe', 'Microsoft\\Edge\\Application\\msedge.exe'];
    const places = process.platform === 'win32' ? [process.env.ProgramFiles, process.env['ProgramFiles(x86)'], process.env.LOCALAPPDATA].filter(Boolean).flatMap((folder) => on_windows.map((file) => path.join(folder, file)))
        : [...everywhere(['chromium', 'chromium-browser', 'google-chrome', 'google-chrome-stable', 'microsoft-edge']), chrome];
    const found = process.env.MIRAUI_BROWSER || places.find((file) => fs.existsSync(file));
    if (!found)
        throw new Error('no browser found, MIRAUI_BROWSER=<path of chrome or chromium> says where it is');
    return found;
}

// opens the address in a browser of its own, without a graphics card, so that it's the same everywhere. close() ends it
function open_browser(address, more = []) {
    const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'miraui-browser-'));
    const flags = ['--headless=new', `--user-data-dir=${profile}`, '--no-first-run', '--no-default-browser-check', '--disable-extensions', '--disable-background-networking', '--disable-component-update', '--mute-audio', '--force-color-profile=srgb',
        '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist', ...process.getuid?.() === 0 ? ['--no-sandbox'] : [], ...more]; // for root it has none
    const browser = spawn(find_browser(), [...flags, address], { stdio: ['ignore', 'ignore', 'pipe'], env: { ...process.env, TMPDIR: profile } });
    browser.close = () => new Promise((closed) => {
        const clean_up = async () => {
            for (let i = 0; i < 40 && fs.existsSync(profile); i++) { // parts of it may still write something
                try { fs.rmSync(profile, { recursive: true, force: true }); } catch {}
                await new Promise((later) => setTimeout(later, 50));
            }
            closed();
        };
        if (browser.exitCode !== null || browser.signalCode !== null)
            return clean_up();
        browser.once('exit', clean_up).kill();
        setTimeout(() => browser.kill('SIGKILL'), 5000).unref();
    });
    return browser;
}

// the files of a folder for the browser, and what answer() has for the rest: a page, or nothing for what was only told
function serve(folder, answer) {
    const types = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.wasm': 'application/wasm', '.png': 'image/png', '.webmanifest': 'application/manifest+json' };
    const server = http.createServer(async (request, response) => {
        const { pathname } = new URL(request.url, 'http://localhost');
        const body = [];
        for await (const part of request)
            body.push(part);
        const page = answer(pathname, Buffer.concat(body).toString());
        if (page !== undefined)
            return response.writeHead(200, { 'Content-Type': types['.html'], 'Cache-Control': 'no-store' }).end(page);
        const file = path.join(folder, path.normalize(decodeURIComponent(pathname)));
        fs.readFile(file, (error, bytes) => response.writeHead(error ? 404 : 200, { 'Content-Type': types[path.extname(file)] || 'application/octet-stream', 'Cache-Control': 'no-store' }).end(bytes));
    });
    return new Promise((ready) => server.listen(0, '127.0.0.1', () => ready({ address: `http://127.0.0.1:${server.address().port}`, close: () => { server.closeAllConnections(); server.close(); } })));
}

async function run(program, args) {
    const page = `<!doctype html><meta charset="utf-8"><title>${path.basename(program)}</title><body><script>
        const tell = (what, text) => { const to = new XMLHttpRequest(); to.open('POST', what, false); to.send(text); }; // one after the other, also while main() runs
        const ended = (code) => tell('/ended', String(code));
        window.onerror = (what) => { tell('/complains', what); ended(1); };
        window.onunhandledrejection = (e) => window.onerror(String(e.reason));
        var Module = { arguments: ${JSON.stringify(args).replace(/</g, '\\u003c')}, print: (line) => tell('/prints', line), printErr: (line) => tell('/complains', line), postRun: () => ended(EXITSTATUS), onAbort: () => ended(134) };
    </script><script src="/${encodeURIComponent(path.basename(program))}" onerror="window.onerror('${path.basename(program)} isn\\'t there')"></script>`;
    let end, came = false;
    const ended = new Promise((resolve) => { end = resolve; });
    const server = await serve(path.dirname(path.resolve(program)), (what, text) => {
        came = true;
        if (what === '/')
            return page;
        if (what === '/prints')
            process.stdout.write(text + '\n');
        else if (what === '/complains')
            process.stderr.write(text + '\n');
        else if (what === '/ended')
            end(+text);
        else
            return undefined;
        return '';
    });
    const browser = open_browser(server.address);
    let said = '';
    browser.stderr.on('data', (text) => { said = (said + text).slice(-2000); });
    browser.on('error', (error) => { console.error(`the browser can't be started: ${error.message}`); end(1); });
    browser.on('exit', () => { console.error(`the browser ended\n${said}`); end(1); });
    setTimeout(() => { if (!came) { console.error(`the browser doesn't show anything\n${said}`); end(1); } }, 60000).unref();
    const code = await ended;
    browser.removeAllListeners('exit');
    await browser.close();
    server.close();
    return code;
}

module.exports = { open_browser, serve };
if (require.main === module)
    run(process.argv[2], process.argv.slice(3)).then((code) => { process.exitCode = code; }, (error) => { console.error(error.message); process.exitCode = 1; });
