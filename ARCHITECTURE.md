# WebKit Autoloader 架构

本仓库装的是一个离线主屏幕应用，里面打包了一个由 `third_party/ps5-webkit-remote-loader`
构建的模块化 HTML 页面。WebKit、Wobkot 的固件实现、原生调用的 ROP、Relapse、Poops
和 payload 运行时都归 remote-loader 管；共享的原生安装器辅助函数和 SDK 的 Docker 配方也在那边。
本仓库只提供 `include/installer_config.h`，告诉它应用名、Title ID、资源和日志前缀。
remote-loader 不依赖本仓库。
安装器带一个缓存进度条，并且不需要用户干预就会自动缓存 autoloader 页面。
漏洞利用直接在模块化页面里跑，没有 iframe，也不需要给生成的代码打补丁。

## 运行时

`tools/build_modular_page.py` 把模块化前端目录铺出来（`index.html`、`style.css`、
`app.js`、`src/`、`vendor/wobkot/`、`offsets/`、`shared/`、`payloads/` 以及 payload ELF）。
入口页（`index.html`）很轻（约 1.3 KB），所有脚本、Wobkot 固件数据和二进制 payload
都通过 HTML5 AppCache（`cache.appcache`）逐项预缓存，再用普通的相对 URL 去请求。
这样 Wobkot 启动时 JavaScript 堆几乎是空的，能避开 PS5 上的内存不足（OOM）崩溃。

autoloader 首先跑 `payloads/autoloader.js`，它是选择编排器：

1. `isElfldrRunning(api)` 通过回环 TCP 连一下 `127.0.0.1:9021`。如果已经有 ELF loader
   在接连接，说明环境已经就绪：记一条成功日志，跳过内核漏洞利用和 autoload，干净退出。
2. `isJailbroken(api)` 探一下进程是不是已经有 root 权限（`syscall(24)` 返回 `uid 0`）。
   已经越狱就跳过内核漏洞利用和 autoload。
3. 确实需要利用时，`selectExploit(api)` 按自动策略选：
   - **3.00–6.x**：Wobkot Relapse（Poops 的档位从 7.00 才开始）
   - **12.02–13.60**：Wobkot Relapse
   - **7.00–12.00，且网络接口可用**：Wobkot Relapse
   - **7.00–12.00，离线**：Poops
4. 跑内核漏洞利用之前，编排器先把选中的漏洞利用代码、`payloads/autoload.js` 和目标
   payload ELF 预取回来。Wobkot 那些延后加载的脚本和二进制各自是独立的 AppCache 条目。
5. 编排器用 `await api.executePayload(exploitCode)` 执行选中的漏洞利用。两条路都用
   Wobkot 的 userland 和屏幕日志。Poops 只在被选中时才惰性启动它那套隔离的 worker 链后端。
   漏洞利用负责打越狱补丁，并在 9021 端口把 `elfldr` 拉起来。
6. 然后编排器用 `await api.executePayload(autoloadCode, [elfName, elfBytes])` 执行
   `autoload.js`，把预取的 ELF 暂存到匿名内存，再流式送到回环 9021 上的 `elfldr`。

安装与分发流程是全自动的：

1. 安装器页面加载。所有支持的固件（3.00–13.60）都不用用户干预、不用手动选漏洞利用，
   直接开始缓存。
2. 只有当发请求的固件不受支持时，服务端才不发 `manifest="/cache.appcache"` 属性，
   在 AppCache 启动之前就把它掐掉。支持的固件立刻带上这个属性。
3. 模块化文件被逐项下载进 AppCache。
4. 缓存完成后，页面校验 `__complete__` 标记，并调用 `/install` 创建主屏幕快捷方式。
5. 以后从主屏幕启动时，指针页（`/app/index.html`）会检查缓存是否完整，
   然后直接跳到 `/app/<version>/index.html`。

服务端唯一的"选择"逻辑，就是按请求决定 `/index.html` 要不要带
`manifest="/cache.appcache"` 属性。它不在内存里也不在 C 变量里存任何选择状态。

Wobkot 适配层在跑 WebKit 之前就把不支持的固件挡掉了。可用范围是 3.00–13.60。
Poops 的兼容偏移覆盖 7.00–13.60，但选择逻辑只在 12.00 及以下用它。
原来的 Lua 转换层不再打包。

## 构建

构建过程直接铺上游 remote-loader 的源码，不打补丁：

- `make page`：校验/下载依赖，然后把 remote-loader 的 Wobkot 运行时、Poops 兼容资源、
  两个漏洞利用 payload、`autoloader.js`、`autoload.js` 和目标 ELF 铺到 `build/autoloader/`。
- `make all`：铺安装器页、稳定版指针页和生成的 HTML；生成压缩过的 C 注册表与 AppCache 清单；
  用 PS5 SDK 编出 `installer.elf`。两个安装器都编 remote-loader 的 `installer/common` 源码；
  各自产品的主循环和 HTTP 路由留在各自仓库里。
  SDK 和 libmicrohttpd 由 remote-loader 的 Docker 配方提供。
- `make host HOST_PAYLOAD=<installer.elf>`：把携带该安装器的模块化设置页构建出来，
  再用 remote-loader 的 `tools/build_host.py` 打成 `webkit-autoloader-host.py`。
  在没装 SDK 的机器上构建 host 时，`HOST_PAYLOAD` 请用带版本号的 ELF 路径，
  不要指向原生的 `installer.elf` 目标。
- `make dev`：在 localhost:8123 上把生成的页面跑起来。
- `make clean`：删掉生成的页面、注册表和没带版本号的产物；`build/deps/` 里校验过的下载
  会保留，方便离线重建。

`frontend/autoloader/style.css` 和 `app.js` 提供 autoloader 页面与 PC 设置页上的
日志面板、进度条和状态页脚。脚本把已有的控制台搬进面板，并观察它的日志行来推进度；
它从不包裹漏洞利用，也不替换它的 API。完成判定等队列汇总（包括 payload 清理）。
已经有 ELF loader 在跑时会显示为"已在运行"，失败则留在日志里可见。
页面模板提供页脚上的版本号和构建时间。AppCache 装好之后不需要任何外部网络资源。

`tools/download_deps.sh` 下载固定版本的 itsPLK elfldr 与 unified-autoloader 发行资产，
并把校验过的摘要（sidecar）缓存下来。kexp 是 remote-loader 打包的那个二进制。
初始化子模块要递归，因为 remote-loader 把 Wobkot 当作自己的子模块固定住：

```sh
git submodule update --init --recursive
```

`build_release.sh` 只固定一次 `BUILD_VERSION`，让 Docker、HTML/缓存生成和 PC host 打包
用同一个版本号，然后写出带版本号的 ELF/Python 产物。GitHub Actions 还会把 Python host
打成 Windows 可执行文件。

目标 payload ELF 会被拷进模块化 AppCache 树：离线页面放 unified-autoloader，
PC 设置 host 放安装器 ELF。

## 离线安装

安装器只在 `127.0.0.1:18181` 上提供服务。所有支持的固件（3.00–13.60）都立刻开始缓存，
不弹手动选择。页面显示 AppCache 下载进度，缓存完成后（`cached`、`noupdate` 或
`updateready`）调用 `/install`。被缓存的是统一 autoloader 页面（`index.html`）。
创建主屏幕快捷方式之前，安装器会先校验版本标记。缓存出错时安装器继续运行，
并提供一个需用户确认的"清除 WebKit 数据"操作；之后原生安装器会重新打开浏览器重试。

缓存布局是：

```text
/index.html                  installer/cache entry
/logo.svg                    installer logo asset
/cache.appcache              generated manifest
/app/index.html              stable homescreen pointer
/app/<version>/index.html    unified autoloader page (orchestrator + exploit assets)
/app/<version>/__complete__  version marker, last in CACHE
```

指针页会先校验标记再跳转，跳到 `/app/<version>/index.html`。
缓存不完整时应用起不来。HTTP 服务原样发出模块化文件；只有当发请求的固件不受支持时，
才不给安装器带 manifest 属性，在 AppCache 启动之前就掐掉。

`SIMULATE=1|2` 和 `tools/build_cache_corruption_test_elfs.sh` 可以用于缓存在真机上坏掉
之后的修复测试。

## 验证

`make test-native` 在 Linux（或 SDK 容器）里跑 remote-loader 的公共原生辅助函数测试。
PS5 的服务都是桩，所有 `/user` 文件系统操作都重定向到临时目录。测试覆盖：两种应用配置下的
安装与更新、内嵌资源、服务错误、通知、浏览器启动、前台用户清理、超长日志截断和 raw DEFLATE。
原生 ELF 编译仍然要用 PS5 SDK。

`make test` 跑五套离线测试。`tools/test_modular_build.py` 校验铺出来的 Wobkot 目录是干净的、
带 Poops 的隔离兼容资源、且没有 Lua 运行时。`tools/test_elfldr_check.js` 校验回环探测
和队列停止行为。`tools/test_autoload_payload.js` 覆盖收尾 payload：ELF 暂存、交给 elfldr、
短写 socket 和清理。`tools/test_installer.js` 检查安装器的缓存事件、标记闸门、
裸加载时的立即自动缓存、错误处理、修复确认和指针跳转。
`tools/test_selection_flow.js` 检查：所有支持的固件都会自动开始缓存；不支持的固件会被挡住并拒绝；
指针会路由到 `index.html`；`selectExploit()` 遵循固件/网络策略；`autoloader.js` 第一个跑，
并且漏洞利用失败后拒绝执行最后交给 `autoload.js` 这一步；模块化 Wobkot 文件会被铺好并缓存。
缓存修复失败那部分由 `SIMULATE=1|2` 构建和 `tools/build_cache_corruption_test_elfs.sh` 覆盖。

以上这些都没法证明漏洞利用的稳定性；那必须在 PS5 真机上跑。
