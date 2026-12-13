// autoloader 会构建一个单独的 standalone index.html 页面，里面装着
// 作为统一编排器的 payloads/autoloader.js。运行时：
//   1. 先探 127.0.0.1:9021 上有没有活着的 ELF loader。
//   2. 再探这个进程是不是已经越狱（uid 0）。
//   3. 需要利用时，调用 Wobkot Relapse。
//   4. 用 api.executePayload() 动态执行选中的漏洞利用。
//   5. 动态执行 autoload.js，把 autoload.elf 流式送给 elfldr。
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const FW = ['3.00', '3.10', '3.20', '4.00', '4.02', '4.03', '4.50', '4.51',
  '5.00', '5.02', '5.10', '5.50', '6.00', '6.72', '7.00', '7.61', '8.60', '9.00', '9.05', '9.60',
  '10.01', '11.00', '11.40', '12.00', '12.02', '12.70', '13.00', '13.60'];

/* ---- 安装器页：frontend/installer-page/index.html ------------------- */

function loadPage(options) {
  const html = fs.readFileSync('frontend/installer-page/index.html', 'utf8');
  const code = html.match(/<script>([\s\S]*?)<\/script>/)[1]
    .replaceAll('[[VERSION_PLACEHOLDER]]', 'test-version');
  const nodes = Object.fromEntries(['status', 'repair', 'progress', 'percent', 'detail', 'progressBar', 'logContainer',
    'cacheCorruptOverlay', 'cancelRepair', 'repairMessage']
    .map(key => [key, { hidden: true, className: '', textContent: '', style: {}, focus() {},
      setAttribute(key, value) { this[key] = String(value); },
      removeAttribute(key) { delete this[key]; } }]));
  nodes.status.textContent = 'Caching content...';
  nodes.progress.hidden = false;
  nodes.percent.hidden = false;
  nodes.progress['aria-valuenow'] = '0';
  const saved = new Map(Object.entries(options.seed || {}));
  const listeners = {};
  const requests = [];
  const logRequests = [];
  let swaps = 0;
  let target;
  const sandbox = {
    URLSearchParams,
    XMLHttpRequest: function () {
      this.open = (method, path) => { this.path = path; };
      this.send = () => { logRequests.push(this); };
      this.abort = () => { this.aborted = true; };
      this.getResponseHeader = () => '42';
    },
    document: { getElementById: key => nodes[key] },
    navigator: {
      userAgent: options.fw ? 'PlayStation 5/' + options.fw : (options.ua !== undefined ? options.ua : 'Mozilla/5.0'),
    },
    localStorage: {
      getItem: key => (saved.has(key) ? saved.get(key) : null),
      setItem: (key, value) => { saved.set(key, value); },
      removeItem: key => { saved.delete(key); },
    },
    location: { search: options.search || '', pathname: '/', replace: p => { target = p; } },
    confirm: () => !!options.confirm, setTimeout: () => {},
    fetch: async (path) => {
      requests.push(path);
      if (path.endsWith('__complete__')) return { text: async () => options.incomplete ? 'wrong' : 'test-version' };
      return { ok: !options.requestFails };
    },
    applicationCache: options.noCache ? undefined : {
      UNCACHED: 0, UPDATEREADY: 4, CACHED: 5,
      status: options.status === undefined ? 4 : options.status,
      addEventListener: (event, fn) => { listeners[event] = fn; },
      swapCache() { if (this.status !== this.UPDATEREADY) throw new Error('The object is in an invalid state'); swaps++; },
    },
  };
  sandbox.window = sandbox;
  vm.createContext(sandbox);
  vm.runInContext(code, sandbox);
  return { nodes, listeners, saved, requests, logRequests, swaps: () => swaps, target: () => target };
}

const flush = () => new Promise(resolve => setImmediate(resolve));

/* ---- 指针页：frontend/pointer/index.html ----------------------------- */

function loadPointer(options) {
  const html = fs.readFileSync('frontend/pointer/index.html', 'utf8');
  const code = html.match(/<script>([\s\S]*?)<\/script>/)[1]
    .replaceAll('[[VERSION_PLACEHOLDER]]', 'test-version')
    .replaceAll('[[APP_DIR_PLACEHOLDER]]', 'test-version');
  const nodes = { status: { textContent: '' } };
  const saved = new Map(Object.entries(options.seed || {}));
  let target;
  const sandbox = {
    URLSearchParams,
    document: { getElementById: key => nodes[key] },
    navigator: {
      userAgent: options.fw ? 'PlayStation 5/' + options.fw : (options.ua !== undefined ? options.ua : 'Mozilla/5.0'),
    },
    localStorage: { getItem: key => (saved.has(key) ? saved.get(key) : null) },
    location: { search: options.search || '', replace: path => { target = path; } },
    fetch: async () => ({ text: async () => (options.incomplete ? 'wrong' : 'test-version') }),
  };
  sandbox.window = sandbox;
  vm.createContext(sandbox);
  vm.runInContext(code, sandbox);
  return { nodes, target: () => target };
}

/* ---- autoloader 编排器：payloads/autoloader.js ----------------------- */

const autoloaderSrc = fs.readFileSync('payloads/autoloader.js', 'utf8');

function testSelectExploit() {
  const sandbox = {};
  vm.createContext(sandbox);
  const code = `(function() {
    ${autoloaderSrc.replace('return async function', 'return selectExploit; return async function')}
  })()()`;
  return vm.runInContext(code, sandbox);
}

(async () => {
  // 1. 所有 Wobkot 支持的固件裸加载就开始缓存，不需要
  //    用户交互或手动选择。
  for (const fw of FW) {
    const page = loadPage({ fw });
    assert(Object.keys(page.listeners).length > 0,
      fw + ': caching must start immediately without user intervention');
    assert.equal(page.nodes.progress.hidden, false);
    assert.equal(page.logRequests[0].path, '/logs?pos=0');
  }

  // 2. 不支持的固件直接拒绝，并给服务端发 /exit。
  for (const deadFw of ['2.50', '14.00']) {
    const dead = loadPage({ fw: deadFw });
    assert.match(dead.nodes.status.textContent, /不支持的固件/);
    assert.equal(Object.keys(dead.listeners).length, 0, deadFw + ': unsupported firmware must not cache');
    assert(dead.requests.includes('/exit'), 'unsupported firmware must request /exit to stop the installer daemon');
  }

  // 3. 缓存完成即完成安装，并请求 /install。
  for (const event of ['cached', 'noupdate', 'updateready']) {
    const page = loadPage({ fw: '11.00' });
    page.listeners[event]();
    await flush();
    assert.deepEqual(page.requests, ['/app/test-version/__complete__', '/install'],
      event + ': should install once the cache completes');
    assert.match(page.nodes.status.textContent, /安装完成/);
  }

  // 4. 缓存完整时指针页直接跳到那个唯一的 index.html。
  const pointer = loadPointer({ fw: '11.00' });
  await flush();
  assert.equal(pointer.target(), '/app/test-version/index.html');

  const pDeskFw = loadPointer({ ua: 'Mozilla/5.0', search: '?fw=9.05' });
  await flush();
  assert.equal(pDeskFw.target(), '/app/test-version/index.html?fw=9.05');

  for (const badFw of ['2.50', '14.00']) {
    const bad = loadPointer({ fw: badFw });
    await flush();
    assert.equal(bad.target(), undefined, badFw + ' must not redirect');
    assert.match(bad.nodes.status.textContent, /不支持的固件/);
  }

  const incomplete = loadPointer({ fw: '11.00', incomplete: true });
  await flush();
  assert.equal(incomplete.target(), undefined, 'Incomplete cache must not redirect');
  assert.match(incomplete.nodes.status.textContent, /缓存不完整/);

  // 5. 自动派发漏洞利用时用 Wobkot Relapse。
  const choice = testSelectExploit();
  assert.equal(choice.file, 'payloads/relapse.js');
  assert.deepEqual([...choice.args], []);

  // 6. 测 payloads/autoloader.js 里编排器的执行流程
  const AsyncFunction = (async function () {}).constructor;
  const runner = new AsyncFunction('api', autoloaderSrc);

  function makeMockApi(options = {}) {
    const executed = [];
    const logs = [];
    const memory = new Map();
    let next = 0x20000000;
    function pointer(low) {
      return { low: low >>> 0, hi: 0, add32(n) { return pointer(this.low + n); } };
    }
    return {
      executed,
      logs,
      args: ['custom.elf'],
      log: async (msg, type) => { logs.push({ msg, type }); },
      p: {
        malloc: size => { const p = pointer(next); next += size; return p; },
        write1: (p, v) => { memory.set(p.low, v); },
      },
      chain: {
        syscall: async (nr, ...args) => {
          if (nr === 0x61) return pointer(10); // socket fd 10
          if (nr === 0x62) return pointer(options.elfldrRunning ? 0 : -1); // connect 9021
          if (nr === 6) return pointer(0); // close
          if (nr === 24) return pointer(options.jailbroken ? 0 : 1000); // getuid
          throw new Error('Unexpected syscall: ' + nr);
        },
      },
      executePayload: async (code, payloadArgs) => {
        executed.push({ code, payloadArgs });
        return { failed: !!options.exploitFails && executed.length === 1 };
      },
    };
  }

  // 流程 A：9021 上已有 ELF loader → 跳过漏洞利用与 autoload
  {
    const api = makeMockApi({ elfldrRunning: true });
    const run = await runner(api);
    if (typeof run === 'function') await run(api);
    assert.equal(api.executed.length, 0, 'Must not execute any sub-payload if elfldr is running');
    assert(api.logs.some(l => l.msg.includes('ELF loader is already active')));
  }

  // 流程 B：进程已经是 root / 已越狱 → 跳过漏洞利用与 autoload
  {
    const api = makeMockApi({ elfldrRunning: false, jailbroken: true });
    const run = await runner(api);
    if (typeof run === 'function') await run(api);
    assert.equal(api.executed.length, 0, 'Must not execute any sub-payload if already jailbroken');
    assert(api.logs.some(l => l.msg.includes('Process is already jailbroken')));
  }

  // 流程 C：两者都不满足 → 先跑 Relapse，再跑 autoload.js。
  {
    const api = makeMockApi({ elfldrRunning: false, jailbroken: false });
    // 给内嵌文件 mock 全局 fetch
    const origFetch = globalThis.fetch;
    globalThis.fetch = async (url) => ({
      ok: true,
      text: async () => '// code for ' + url,
    });
    try {
      const run = await runner(api);
      if (typeof run === 'function') await run(api);
      assert.equal(api.executed.length, 2, 'Must execute exploit then autoload.js');
      assert.match(api.executed[0].code, /relapse\.js/);
      assert.deepEqual(api.executed[0].payloadArgs, []);
      assert.match(api.executed[1].code, /code for .*?autoload\.js/);
      assert.equal(api.executed[1].payloadArgs[0], 'custom.elf');
    } finally {
      globalThis.fetch = origFetch;
    }
  }

  // 内核利用失败时，autoload.js 必须仍然是最后一个且没被执行。
  {
    const api = makeMockApi({ elfldrRunning: false, jailbroken: false, exploitFails: true });
    const originalFetch = globalThis.fetch;
    globalThis.fetch = async url => ({ ok: true, text: async () => '// code for ' + url });
    try {
      const run = await runner(api);
      if (typeof run === 'function') await assert.rejects(run(api), /failed; refusing/);
      assert.equal(api.executed.length, 1);
      assert.match(api.executed[0].code, /relapse\.js/);
    } finally {
      globalThis.fetch = originalFetch;
    }
  }

  // 7. 模块化 AppCache 的构建结构：
  const makefile = fs.readFileSync('Makefile', 'utf8');
  assert(makefile.includes('build/autoloader'),
    'Makefile must stage the modular autoloader');
  assert(!makefile.includes('build/autoloader/$$chain.html'),
    'Makefile should not build separate chain pages');

  // 生成的 frontend/dist 可能来自旧构建。模块化暂存
  // 测试会构造干净的树，并校验 Wobkot Relapse 资产。

  // 8. 服务端不保存选择状态，每次请求都动态决定 manifest：
  const httpServer = fs.readFileSync('src/http_server.c', 'utf8');
  for (const gone of ['selected_exploit', 'active_exploit', '# selected exploit']) {
    assert(!httpServer.includes(gone), 'src/http_server.c still references ' + gone);
  }
  assert(!/^static atomic_int .*exploit/m.test(httpServer),
    'the server must not keep a remembered choice');
  for (const present of [
    'static int firmware_supported(struct MHD_Connection *conn) {',
    'return fw >= 3.00f && fw <= 13.60f;',
    'int cache_allowed = firmware_supported(conn);',
    'if (entry_page && !cache_allowed) {',
  ]) {
    assert(httpServer.includes(present),
      'src/http_server.c should still gate the manifest per request: ' + present);
  }

  console.log('Selection flow passed: Wobkot Relapse dispatch, ' +
    'orchestrator-first/autoload-last execution, and one modular index page.');
})().catch(error => { console.error(error); process.exitCode = 1; });
