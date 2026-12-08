// PS5 WebKit Autoloader：统一编排器。
//
// 1. 先看回环 9021 端口上是不是已经有 ELF loader 守护进程在监听。
// 2. 再看这个进程是不是已经提权（uid 0）。
// 3. 需要利用时，按固件版本与网络状态，在 Poops 与 Wobkot Relapse 之间挑一个。
// 4. 内核漏洞利用跑之前，先把要用的资源全部预取。
// 5. 用 api.executePayload() 执行选中的漏洞利用。
// 6. 执行 autoload.js，把目标 ELF 暂存并流式送到 9021 上的 elfldr。

const NR = {
  SOCKET: 0x61,
  CONNECT: 0x62,
  CLOSE: 6,
  GETUID: 24,
};

function failed(val) {
  return (val.low | 0) === -1;
}

async function isElfldrRunning(api) {
  let fd = -1;
  try {
    const addr = api.p.malloc(16, 1);
    for (let i = 0; i < 16; i++) api.p.write1(addr.add32(i), 0);
    // sockaddr_in：长度 16、AF_INET(2)、端口 9021(0x233d)、127.0.0.1
    [16, 2, 0x23, 0x3d, 127, 0, 0, 1].forEach((v, i) => api.p.write1(addr.add32(i), v));

    const socket = await api.chain.syscall(NR.SOCKET, 2, 1, 0);
    if (failed(socket)) return false;
    fd = socket.low | 0;

    const connected = await api.chain.syscall(NR.CONNECT, fd, addr, 16);
    return (connected.low | 0) === 0;
  } catch {
    return false;
  } finally {
    if (fd >= 0) {
      try { await api.chain.syscall(NR.CLOSE, fd); } catch {}
    }
  }
}

async function isJailbroken(api) {
  try {
    const uid = await api.chain.syscall(NR.GETUID);
    return (uid.low | 0) === 0;
  } catch {
    return false;
  }
}

function selectExploit() {
  return {
    file: "payloads/relapse.js",
    fallback: "relapse.js",
    args: [],
    reason: "Wobkot Relapse",
  };
}

async function fetchText(primary, fallback) {
  try {
    const res = await fetch(primary);
    if (res.ok) return await res.text();
  } catch (e) {}
  if (fallback) {
    const res2 = await fetch(fallback);
    if (res2.ok) return await res2.text();
  }
  throw new Error("Could not load " + primary);
}

return async function (api) {
  await api.log("[*] WebKit Autoloader initialized", "info");

  // 第 1 步：看 ELF loader 是不是已经在跑
  const elfldrActive = await isElfldrRunning(api);
  if (elfldrActive) {
    await api.log("[+] ELF loader is already active on 127.0.0.1:9021. Skipping kernel exploit and autoload.", "success");
    return;
  }

  await api.log("[*] No active ELF loader on 9021.", "info");

  // 第 2 步：看是不是已经越狱
  const jb = await isJailbroken(api);
  if (jb) {
    await api.log("[+] Process is already jailbroken (uid 0). Skipping kernel exploit and autoload.", "success");
    return;
  }

  // 第 3 步：决定跑哪个漏洞利用
  const choice = selectExploit(api);
  await api.log(`[*] Auto-dispatch: selected ${choice.file} (${choice.reason})`, "info");

  // 第 4 步：内核漏洞利用跑之前，先把要用的资源全部取回来
  const exploitCode = await fetchText(choice.file, choice.fallback);
  const autoloadCode = await fetchText("payloads/autoload.js", "autoload.js");

  const elfName = (api && Array.isArray(api.args) && api.args[0]) || "autoload.elf";
  await api.log(`[*] Pre-fetching ${elfName}...`, "info");
  let elfBytes = null;
  try {
    const elfResp = await fetch(elfName);
    if (elfResp.ok) {
      elfBytes = await elfResp.arrayBuffer();
    }
  } catch (e) {}

  // 第 5 步：运行选中的漏洞利用
  const exploitResult = await api.executePayload(exploitCode, choice.args || []);
  if (exploitResult && exploitResult.failed)
    throw new Error(choice.file + " failed; refusing to send the ELF payload");

  // 第 6 步：把 autoloader ELF 送过去
  await api.log(`[*] Staging and sending ${elfName}...`, "info");
  await api.executePayload(autoloadCode, [elfName, elfBytes]);
};
