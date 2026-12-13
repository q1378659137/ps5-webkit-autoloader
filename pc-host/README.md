# PC 版 setup host

setup host 由 remote-loader 的 `tools/build_host.py` 生成；本仓库不另外维护一套
DNS/HTTPS 实现。生成出来的 `webkit-autoloader-host_v<version>.py` 里内嵌了基于 Wobkot
的模块化页面，页面带着安装器 ELF 和一张 TLS 证书。选择编排器会按固件版本和网络状态，
自动在 Wobkot Relapse 与 Poops 之间挑一个。
它只用 Python 标准库。

运行生成的脚本，把 PS5 的 DNS 设成那台 PC 的 IP，然后打开 设定 →
用户指南。页面会跑漏洞利用和安装器；装完重启一次。
在需要提权才能绑 53/443 端口的系统上，用 sudo 运行。

只想做个本地 HTTP 检查（不走 DNS、不走 HTTPS）：

```sh
python3 webkit-autoloader-host_v<version>.py --no-dns --no-https --http-port 8123
```

上游 host 的其它选项用 `--help` 看。`--extract <目录>` 可以把内嵌页面导出来。
用 `./build_release.sh` 构建两个带版本号的产物；也可以只用手上已有的安装器构建 host：

```sh
make host HOST_PAYLOAD=webkit-autoloader-installer_v<version>.elf
```
