/*
 * WebKit Autoloader 安装器 —— 主入口
 *
 * 这是一个原生 PS5 ELF：起一个临时 HTTP 服务，打开浏览器去缓存页面（或一组页面），
 * 缓存完成后（走 /install 路由）装上主屏幕快捷方式，然后自己退出。
 * 之后从主屏幕启动时，直接用离线缓存的内容。
 *
 * 这个文件负责：进程初始化、信号处理、MHD 生命周期、退出。
 */

#include <microhttpd.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include "wkali.h"
#include "http_server.h"
#include "ps5_launcher.h"

static pid_t find_pid(const char *name) {
    int mib[4] = {1, 14, 8, 0};
    pid_t mypid = getpid();
    pid_t pid = -1;
    size_t buf_size;
    uint8_t *buf;

    if (sysctl(mib, 4, 0, &buf_size, 0, 0)) {
        installer_log("[WKALI] sysctl failed\n");
        return -1;
    }

    if (!(buf = malloc(buf_size))) {
        installer_log("[WKALI] 内存分配失败\n");
        return -1;
    }

    if (sysctl(mib, 4, buf, &buf_size, 0, 0)) {
        installer_log("[WKALI] sysctl failed\n");
        free(buf);
        return -1;
    }

    /* KERN_PROC_ALL 扫描 —— 直接按 FreeBSD 12 的 struct kinfo_proc 偏移取值
     * （PS5 内核暴露的那套）：ki_pid 在 72，ki_tdname 在 447
     * （与 ps5-payload-dev SDK 里 klib 的布局一致）。这些偏移是 ABI 相关的，
     * 内核结构一变就要重新核对。 */
    for (uint8_t *ptr = buf; ptr < (buf + buf_size);) {
        int ki_structsize = *(int *)ptr;
        pid_t ki_pid = *(pid_t *)&ptr[72];
        char *ki_tdname = (char *)&ptr[447];

        ptr += ki_structsize;
        if (!strcmp(name, ki_tdname) && ki_pid != mypid) {
            pid = ki_pid;
        }
    }

    free(buf);
    return pid;
}

/* PS5 系统调用（内部用） */
extern int sceNetCtlInit();
extern int sceUserServiceInitialize(void *);
extern int sceUserServiceGetForegroundUser(int *);

__attribute__((used)) volatile const char wkali_version_sig[] =
    "WKALI_VER:" WKAL_FULL_VERSION;

int main(void) {
    struct MHD_Daemon *daemon;
    pid_t pid;

    syscall(SYS_thr_set_name, -1, WKALI_THREAD_NAME);

    /* 结束掉之前残留的安装器进程 */
    while ((pid = find_pid(WKALI_THREAD_NAME)) > 0) {
        if (kill(pid, SIGKILL)) {
            installer_log("[WKALI] 结束进程失败\n");
            return EXIT_FAILURE;
        }
        sleep(1);
    }

    installer_log("[WKALI] WebKit Autoloader 安装器 v%s（PLK 构建，%s）正在端口 %d 启动…\n",
                   WKAL_FULL_VERSION, WKAL_BUILD_TIME, WKALI_PORT);

    /* 初始化 PS5 系统服务 */
    int err;
    if ((err = sceNetCtlInit()) == 0) {
        installer_log("[WKALI] 网络控制器已初始化。\n");
    } else {
        installer_log("[WKALI] sceNetCtlInit 失败：0x%08X\n", err);
    }

    int user_prio = 256;
    if ((err = sceUserServiceInitialize(&user_prio)) == 0) {
        installer_log("[WKALI] 用户服务已初始化。\n");
    } else {
        installer_log("[WKALI] sceUserServiceInitialize 失败：0x%08X\n", err);
    }

    /* 主屏幕应用只在浏览器缓存完成之后（走 /install 路由）才安装/更新，
     * 所以绝不会为一个不完整的缓存建快捷方式。启动阶段不做任何与应用相关的事。 */
    signal(SIGPIPE, SIG_IGN);
    signal(SIGHUP, SIG_IGN);
    signal(SIGTERM, SIG_IGN);

    /* 用线程池起 MHD 守护进程，应付并发的 AppCache 请求。 */
    daemon = MHD_start_daemon(MHD_USE_INTERNAL_POLLING_THREAD | MHD_USE_DEBUG,
                              WKALI_PORT, NULL, NULL, &http_on_request,
                              NULL, 
                              MHD_OPTION_THREAD_POOL_SIZE, (unsigned int)8,
                              MHD_OPTION_END);

    if (NULL == daemon) {
        installer_log("[WKALI] HTTP 服务启动失败！\n");
        installer_notify("WebKit Autoloader 安装器：出错了\nHTTP 服务启动失败");
        return 1;
    }

    installer_log("[WKALI] 服务已运行，等待浏览器缓存内容…\n");

    /* 取当前前台用户 ID 拼进前端 URL，界面里的提示才能显示
     * 正确的 /user/home/<userid>/webkit/shell/ 路径。 */
    int uid = -1;
    char uid_param[32] = "";
    if (sceUserServiceGetForegroundUser(&uid) == 0 && uid > 0) {
        snprintf(uid_param, sizeof(uid_param), "&uid=%08x", (unsigned int)uid);
    }

    /* 用带版本号的 URL 打开浏览器，这样 "/" 这个旧的 AppCache 主条目
     * 不会被上一次安装的内容顶掉。 */
    char browser_url[256];
    snprintf(browser_url, sizeof(browser_url),
             "http://127.0.0.1:%d/?v=%s%s", WKALI_PORT, WKAL_FULL_VERSION, uid_param);
    ps5_launch_browser(browser_url);

    /* 主循环 —— 一直转，直到 /install 成功（同时装好主屏幕应用）
     * 并把 http_keep_running 置 0 */
    int webkit_clear_attempts = 0;

    while (atomic_load(&http_keep_running)) {
        /* 看前端是不是请求了清除 WebKit 数据 */
        if (atomic_load(&webkit_data_cleared)) {
            atomic_store(&webkit_data_cleared, 0);
            webkit_clear_attempts++;

            if (webkit_clear_attempts <= 1) {
                /* 重新拉起浏览器之前，先给 HTTP 响应一点时间发完 */
                usleep(500000);
                installer_log("[WKALI] 清除 WebKit 数据后正在重启浏览器（第 %d 次）…\n",
                          webkit_clear_attempts);
                char retry_url[256];
                snprintf(retry_url, sizeof(retry_url),
                         "http://127.0.0.1:%d/?v=%s%s&retry=1",
                         WKALI_PORT, WKAL_FULL_VERSION, uid_param);
                ps5_launch_browser(retry_url);
            } else {
                installer_log("[WKALI] 已尝试清除 WebKit 数据 %d 次，不再重启浏览器。\n",
                          webkit_clear_attempts);
            }
        }
        usleep(100000); /* 100ms sleep */
    }

    if (atomic_load(&install_completed)) {
        installer_notify("WebKit Autoloader v%s cached successfully!", WKAL_FULL_VERSION);
    }
    installer_log_wakeup();

    /* 在强杀 MHD 守护进程和所有 socket 之前，给 /logs 线程半秒钟醒来，
     * 把最后几行日志从网络发出去。 */
    usleep(500000); 

    if (daemon)
        MHD_stop_daemon(daemon);

    sleep(1);

    return 0;
}
