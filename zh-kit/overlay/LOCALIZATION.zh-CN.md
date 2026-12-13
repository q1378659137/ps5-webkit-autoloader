# 汉化记录（简体中文）

上游：<https://github.com/itsPLK/ps5-webkit-autoloader>
本仓库：<https://github.com/q1378659137/ps5-webkit-autoloader>（简体中文分支）

**更新上游只做一件事**：

```sh
python tools/zh-relocalize.py                 # 克隆上游 → 备份 → 清空 → 重放汉化 → 自检
python tools/zh-relocalize.py --into D:/tmp/zh  # 先试跑到临时目录，本地原封不动
python tools/zh-relocalize.py --check          # 只比对，看上游这次改了什么
python tools/zh-relocalize.py --ref v0.8.4     # 指定 tag
```

不要在旧树上 merge/rebase —— 每次都从上游最新代码重铺，汉化由 `zh-kit/` 重放。

## 1. 汉化了什么

| 位置 | 内容 | 归类 |
| --- | --- | --- |
| `frontend/installer-page/index.html` | PS5 上那个"安装完成"页：标题、状态行、提示、修复弹窗、全部错误文案（31 条）；`lang="zh-CN"`、字体栈补 CJK | 整份覆盖（overlay） |
| `frontend/pointer/index.html` | 指针页：`Loading...`、不支持固件、缓存不完整 | 补丁 |
| `frontend/autoloader/index.html`、`app.js` | 标题、HUD 的 `FW --`、进度条 16 条状态、页脚 | 补丁 |
| `src/main.c`、`src/http_server.c`、`include/*.h` | 全部注释 | 补丁 |
| `payloads/*.js` | 全部注释 | 补丁 |
| `tools/*.py`、`tools/*.sh`、`Makefile`、`build_release.sh` | 注释与 docstring | 补丁 |
| `README.md`、`ARCHITECTURE.md`、`CHANGELOG.md`、`DONATE.md`、`pc-host/README.md` | 全文中文 | 整份覆盖（overlay） |
| `README.en.md` | 上游英文 README 原文 | 重建时从上游生成 |
| `tools/test_installer.js`、`tools/test_selection_flow.js` | 断言里的界面文案换成中文（否则测试挂在 `/Installed/`） | 补丁 |

只动自然语言：`zh-relocalize.py` 最后会断言"**两边去掉注释后代码必须一致**"
（`frontend/autoloader/app.js` 例外，它的文案本身在字符串里，比对时把字符串掏空；
两个测试文件例外，它们的断言就是界面文案，已在 §4 说明）。

## 2. 刻意没译的东西

| 位置 | 为什么 |
| --- | --- |
| `third_party/**` | 上游 remote-loader / elfldr / unified-autoloader / payload-manager 的代码，随子模块更新，译了下次就被覆盖 |
| `payloads/*.js` 里的协议串（`127.0.0.1:9021`、socket 常量） | 协议 |
| `tools/gen_file_registry.py` 里写进 `cache.appcache` 的那行 `# WebKit Autoloader v… (built …)` | **被下游工具用正则解析**（`ps5-webkit-autoloader-esp32` 的 `sync-payload-pages.py`），译了会解析失败 |
| `tools/test_elfldr_check.js` 里的日志/状态串 | 断言的是诊断输出，不是界面 |
| `CHANGELOG.md` 的版本号、日期、提交哈希、链接 | 事实数据 |
| 代码里的变量名、函数名、路由、HTTP 头、`Content-Type`、`[[..._PLACEHOLDER]]` | 不能动 |

## 3. 汉化套件 `zh-kit/`

```
zh-kit/
  overlay/        整份归我们的文件（9 个）：中文 README / ARCHITECTURE / CHANGELOG /
                  DONATE / pc-host 说明 / installer 页面 / 本文档 /
                  tools/zh-relocalize.py / tools/pack-source-zip.py
  patches.json    "原文 → 译文"整块对照（179 条 / 24 个文件）：页面文案 + 代码注释 + 测试断言 + .gitignore
```

`tools/zh-relocalize.py` 和 `tools/pack-source-zip.py` 也放在 overlay 里 ——
上游没有这两个文件，重建时不清空它们就等于下次重建把它们弄丢了。

`tools/zh-relocalize.py` 读这两样重放。上游改了某条文案/注释，对应的补丁会报
`CHANGED UPSTREAM`，改 `patches.json` 里那条再重跑即可。

**改过中文措辞之后**，把 overlay 里那份文件重新抄一遍（就是 `cp` 覆盖
`zh-kit/overlay/` 下的同名文件）；补丁类改动则同步改 `patches.json`。

## 4. 验收

```sh
python tools/zh-relocalize.py --into D:/tmp/zh      # 重建 + 自检（编码 / 代码一致性）
node tools/test_installer.js                        # 5 套离线测试
node tools/test_selection_flow.js
node tools/test_elfldr_check.js
node tools/test_autoload_payload.js
python tools/test_modular_build.py
```

本轮结果（2026-11-23）：

- 重建：`覆盖汉化文件：9 个` · `补丁：132/132 条已就位` · `校验：全部通过`
- 重建出的树与本仓库 **0 差异**（`third_party/` 子模块除外）
- 五套测试全过（`test_elfldr_check.js` 需要 `git submodule update --init --recursive`，
  子模块为空时会报 `ERR_MODULE_NOT_FOUND`，不是汉化的问题）

## 6. 打包源码 zip

```sh
python tools/pack-source-zip.py        # -> out/ps5-webkit-autoloader-zh_v<版本>_<日期>.zip
```

版本号取自 `python tools/gen_version.py --print` 的 base 段（如 `0.8.4`），不手填。
包里有一个顶层目录，解压不会散一地。

排掉：`.git`（含子模块的 gitlink 指针文件）、`__pycache__`/`*.pyc`、`build/`、`dist/`、
`frontend/dist/`、`out/` 自己、`*.bak`、`*.zip`、`*.log`。
**不排** `third_party/**` 里的 `*.elf` / `*.bin` —— 那是子模块自带的构建输入
（`shared/elfldr-ps5-v0.26.elf`、`kexp-v0.8-*.bin`），缺了编不出 payload；
只有根目录下的 `*.elf` / `*.bin` / `*.o` 才是产物，会被排掉。

### 行尾红线（吃过一次亏）

上游源码是 **CRLF**。用编辑器/脚本往里写字时，如果整份按 `\n` 写回，
文件会变成纯 LF：内容没错，但 `git diff` 看起来整文件重写，`zh-relocalize` 的
逐字节比对也会报差异。本轮就因此把 `.gitignore`、`tools/test_installer.js`、
`tools/test_selection_flow.js` 写成了 LF，已按上游恢复 CRLF。

改完这类文件后自查一句：

```sh
python -c "import pathlib,sys;b=pathlib.Path(sys.argv[1]).read_bytes();print(b.count(b'\r\n'), b.count(b'\n'))" <文件>
```

两个数相等才是 CRLF。

## 7. 已知限制

- **installer 页面要重编 ELF 才生效**：这一页在编译时被 `tools/gen_file_registry.py`
  以 raw DEFLATE 压进 installer ELF。改完这里的 HTML 必须重新构建 ELF
  （`./build_release.sh`，需要 Docker / PS5 payload SDK）才会在 PS5 上看到中文。
- `frontend/autoloader/app.js` 的进度判断按日志原文匹配
  （`/Starting Wobkot userland/i` 等），所以 `payloads/*.js` 的日志串**不能译**；
  译了进度条就不动。
- 上游 README 是 `README.en.md`，由重建脚本从上游生成；它的链接指向上游仓库，
  这是英文原文该有的样子。

## 8. 改完之后，什么时候才在 PS5 上看见中文

本地改完不会自动上机 —— 这一点被反复误判过一次，记清楚。

### 8.1 两类页面的来源不同

| 你看到的东西 | 谁在提供 | 内容在哪 |
| --- | --- | --- |
| PS5 浏览器里 `127.0.0.1:18181` 的蓝底"安装完成"页 | installer ELF 里的 HTTP 服务 | 编译时被 `tools/gen_file_registry.py` 用 raw DEFLATE 压进 ELF 的注册表（172 条） |
| 媒体/主屏幕快捷方式打开的 `/app/...` 页面 | 同一个 ELF | 同上（`/app/0.8.4/index.html`、`app.js`、`offsets/*.js`） |
| ESP32 门户页、以及固件里 `host/packed/` 那批 | ESP32 固件（LittleFS） | `pack/pack_payload.py` 打包时从本仓库生成 |

**所以：改 HTML 不等于改 ELF。** ELF 里存的是压缩块，改源文件后必须重新编译 ELF。

实测数据（v0.8.4 发行版 ELF，1,885,440 字节）：

```
/index.html           压缩 4469  解压 15851   ← 蓝底安装器页
/app/0.8.4/index.html 压缩  628  解压  1352
/app/0.8.4/app.js     压缩 1903  解压  5211   ← "Payloads finished" 在这里
```

顺手验证过一件事：汉化后**解压长度更短**，但**压缩长度更大**（中文更难压），
四个页面分别超 3%–9%，塞不回原槽位。所以不能靠二进制打补丁，只能重编。

### 8.2 上线链路（两步，顺序不能反）

1. **本仓库**：推送 → GitHub 上手动跑 `Release On-Demand`（`workflow_dispatch`，`BUILD_TYPE=stable`）
   → 用 Docker 编出新的 installer ELF → 发新 tag 的 release。
2. **esp32 仓库**：推送（改到 `firmware/ host/ pack/ ...` 会触发）→ CI 跑
   `.github/scripts/resolve-payload.sh` 取本仓库最新 release → `pack/pack_payload.sh` 打包
   → 编 4 个板型的固件 → 发 release，并把 `bin/channels.json` 写到 Pages。
3. 刷写工具读 Pages 上的 `bin/channels.json` 拿到新固件 → 重新刷 ESP32 → PS5 上才是中文。

判据：release 正文里有 `payload-ref: <tag>@<sha> fw:<hash>` 这行标记；换了 payload 或固件源码，
这两个值就会变。现网 `0.8.4` 发布于 `2026-11-23T11:38:43Z`，早于本次汉化，所以机上仍是英文。

### 8.3 日志框也汉化了

蓝底页里的黑色日志框显示的是 ELF 的 `installer_log()` 输出。已译 18 条
（`src/main.c`、`src/http_server.c` 的 `[WKALI]` / `[HTTP]` 文案）。
前缀 `[WKALI]` / `[HTTP]` 保留 —— 它们是给人看的分类标记，代码里没有任何地方按它匹配；
页面只是把 `/logs` 推来的文本 `textContent +=` 上去。`Install failed` 这类 HTTP 响应体没动，
那是协议内容，不是界面文案。

## 9. 第五轮：上游 0.9.0 / elfldr v0.28（2026-12-08）

上游 `97710d0`（*update elfldr to v0.28*，版本走到 **0.9.0**）。这轮按老规矩重克隆重放，
同时把之前积压的注释一次性补齐。

### 9.1 上游改了什么

- `payloads/autoloader.js`：`selectExploit()` 现在**按固件版本 + 网络状态**在
  Poops 与 Wobkot Relapse 之间选（FW<7、FW>12 或有网 → Relapse；离线 7.00–12.00 → Poops）。
  文件头那 6 步说明也跟着改了。
- `Makefile`：页面说明里把 "Wobkot Relapse" 改成 "选中的 Poops/Relapse"。
- `third_party/ps5-elfldr` → v0.28，`ps5-webkit-remote-loader` 也前进了一个提交。

### 9.2 这轮做了什么

- 三处漂移重译（`autoloader.js` 头注释、`Makefile` 两段）
- 补译积压的 **66 行注释**：`style.css` 4 条、`test_autoload_payload.js` 8 条、
  `test_elfldr_check.js` 5 条、`test_installer.js` 23 条、`test_selection_flow.js` 26 条
- 整张补丁表按"上游 ↔ 汉化结果"重算：**179 条 / 24 个文件**（最小块 2 行上下文，
  最长 13 行；没有整文件块）
- `third_party/` 是子模块，**必须** `git submodule update --init --recursive --depth 1`；
  不更新的话 `test_elfldr_check.js` 会报 `ERR_MODULE_NOT_FOUND`、
  `test_modular_build.py` 会在 `build_modular_page.py` 挂掉（这轮踩到了）

### 9.3 验收

```
zh-relocalize --into 重放     179/179 补丁 · 校验通过 · 与本地 45 文件 0 差异
test_installer / selection_flow / elfldr_check / autoload_payload   OK
test_modular_build.py                                             OK
```

zip：`out/ps5-webkit-autoloader-zh_v0.9.0_20261208.zip`（562 文件 / 3372.9 KB）

## 10. 第六轮：上游 0.9.1 把批量拷贝加回来了（2026-12-13）

上游 `8736bec`（*bump version to v0.9.1*）。文件没有增删，改动集中在三处：

| 文件 | 改了什么 |
| --- | --- |
| `include/wkali.h` | `WKAL_VERSION` `0.9.0` → `0.9.1`（会触发 app-cache 更新） |
| `payloads/autoload.js` | 重新启用 **批量拷贝**：有 `api.p.writeBytes` 时按 `memoryWindowSize` 一个窗口一次 `TypedArray.set`，没有才退回 4 字节逐个写 |
| `tools/test_autoload_payload.js` | 对应恢复两条测试路径：bulk（断言 `bulkWrites = [0x400 ×4, 0x7]`、`wordWrites = 0`）与 legacy（无 `writeBytes`，断言 `wordWrites = 0x401 + 3`） |

### 10.1 这轮做了什么

- 新译 **7 处注释**：`wkali.h` 两段块注释、`autoload.js` 的批量拷贝说明、`test_autoload_payload.js` 四条
- 补丁表按「上游 ↔ 汉化结果」整张重算：**182 条 / 24 个文件**（最大块 13 行，无整文件块）
- 上一版有 4 条补丁锚点失效（`wkali.h` 版本号变了、测试文件被重写），已随重算一并消除

### 10.2 新踩的坑：子模块 checkout 漏文件

`git submodule update --init --recursive --depth 1` 之后，`third_party/ps5-webkit-remote-loader`
里的 `tools/build_poops_payload.py` 处于 **deleted** 状态（`git status` 显示 ` D`），
`shutil.copytree` 会直接抛 `Errno 2`。

修法（重建前跑一次，或在子模块里执行）：

```sh
git -C third_party/ps5-webkit-remote-loader checkout -- .
git -C third_party/ps5-webkit-remote-loader status --porcelain   # 应为空
```

判断是不是这类问题：报错说某个文件 `No such file or directory`，但你 `ls` 也确实看不到它，
而 `git ls-files -s` 里它是 `100644` —— 那就是 checkout 漏了，不是符号链接。

### 10.3 验收（真实输出）

```
zh-relocalize --into 重放     182/182 补丁 · 校验通过 · 与本地 45 文件 0 差异
third_party 与上游             507 / 507 文件逐字节一致
test_installer / selection_flow / elfldr_check / autoload_payload   OK
test_modular_build.py                                              OK
WKAL_VERSION                                                       0.9.1（上游值，未改）
```

zip：`out/ps5-webkit-autoloader-zh_v0.9.1_20261213.zip`
