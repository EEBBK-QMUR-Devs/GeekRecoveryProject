#include "grp/ui/i18n.h"

#include <cstring>

namespace grp::i18n {
namespace {

struct Pair { const char* en; const char* zh; };

const Pair kPairs[] = {
    {"Files", "文件"}, {"Browse storage", "浏览存储"},
    {"Disks", "磁盘"}, {"Partitions", "分区"},
    {"Backup", "备份"}, {"Protect data", "保护数据"},
    {"Flash", "刷机"}, {"Write images", "写入镜像"},
    {"Terminal", "终端"}, {"Shell access", "命令行"},
    {"Settings", "设置"}, {"Preferences", "偏好设置"},
    {"Network", "网络"}, {"Wi-Fi and USB", "Wi-Fi 与 USB"},
    {"Logs", "日志"}, {"System events", "系统事件"},
    {"About", "关于"}, {"Device info", "设备信息"},
    {"Search apps, files, settings", "搜索应用、文件、设置"},
    {"Recovery workspace", "恢复工作台"},
    {"All tools ready.", "工具已就绪。"},
    {"Device tools, backups and flashing in one place.", "设备工具、备份与刷机，一处完成。"},
    {"AT A GLANCE", "概览"},
    {"Block devices", "块设备"},
    {"Empty folder", "空文件夹"},
    {"No block devices", "没有块设备"},
    {"Refresh", "刷新"},
    {"Open", "打开"},
    {"A-only", "仅 A 分区"},
    {"All apps", "所有应用"}, {"Search apps", "搜索应用"},
    {"Recents", "最近任务"}, {"Clear all", "全部清除"},
    {"No recent items", "暂无最近任务"}, {"Open an app to see it here", "打开应用后会显示在这里"},
    {"Wi-Fi", "Wi-Fi"}, {"Remote", "远程"}, {"Theme", "主题"}, {"GPU", "GPU"},
    {"Read-only", "只读"}, {"Airplane", "飞行模式"}, {"Language", "语言"},
    {"On", "开"}, {"Off", "关"}, {"中文", "中文"}, {"English", "English"}, {"Dark", "深色"}, {"Light", "浅色"},
    {"Notifications", "通知"}, {"System", "系统"}, {"GRP Backup", "GRP 备份"},
    {"Battery 76% - charging", "电量 76% - 充电中"}, {"Backup finished", "备份完成"},
    {"USB-C - about 32 min to full", "USB-C - 约 32 分钟充满"},
    {"userdata.img verified - 12.4 GB", "userdata.img 已校验 - 12.4 GB"},
    {"Close", "关闭"},
    {"Internal", "内部存储"}, {"SD card", "SD 卡"}, {"USB", "USB"}, {"Mounts", "挂载点"},
    {"LOCATIONS", "位置"}, {"Download", "下载"}, {"Documents", "文档"},
    {"Pictures", "图片"}, {"Music", "音乐"}, {"Today", "今天"}, {"Yesterday", "昨天"},
    {"4 items - 1.2 GB free", "4 项 - 1.2 GB 可用"},
    {"Mount", "挂载"}, {"Verify", "校验"}, {"Backup GPT", "备份 GPT"},
    {"Backup targets", "备份目标"},
    {"Choose where the archive should be written", "选择归档写入位置"},
    {"USB drive", "USB 驱动器"}, {"Remote (SFTP)", "远程 (SFTP)"},
    {"Data + apps - 12.6 GB estimated", "数据 + 应用 - 预计 12.6 GB"},
    {"Verify after write - compress with zstd", "写入后校验 - 使用 zstd 压缩"},
    {"Rollback point: grp/2026-11-27-2058", "回滚点：grp/2026-11-27-2058"},
    {"Start backup", "开始备份"},
    {"Drop image here", "拖入镜像"},
    {"or choose a file from storage", "或从存储选择文件"},
    {"Choose file", "选择文件"}, {"PREFLIGHT", "预检"},
    {"Device", "设备"}, {"Target", "目标"}, {"Image", "镜像"}, {"Battery", "电量"},
    {"Flash image", "刷入镜像"},
    {"Appearance", "外观"}, {"Display", "显示"}, {"Security", "安全"},
    {"Storage", "存储"}, {"PIN set", "已设置 PIN"},
    {"connected", "已连接"}, {"Scan", "扫描"}, {"All", "全部"},
    {"Info", "信息"}, {"Warn", "警告"}, {"Error", "错误"},
    {"Geek Recovery", "极客恢复"},
    {"Project - mini PE for recovery", "项目 - recovery 迷你 PE"},
    {"SoC", "SoC"}, {"Kernel", "内核"}, {"Build", "构建"}, {"License", "许可证"},
    {"read-write", "读写"},
    {"A-only, recovery 96 MB", "仅 A 分区，recovery 96 MB"},
    {"Device tools, backups and flashing in one place.", "设备工具、备份与刷机，一处完成。"},
};

Lang g_lang = Lang::En;

}  // namespace

Lang lang() { return g_lang; }

void set_lang(Lang l) { g_lang = l; }

bool toggle() {
    g_lang = (g_lang == Lang::En) ? Lang::Zh : Lang::En;
    return g_lang == Lang::Zh;
}

const char* lang_label() { return g_lang == Lang::Zh ? "中文" : "English"; }

std::string_view localize(std::string_view text) {
    if (g_lang == Lang::En) return text;
    for (const auto& p : kPairs) {
        if (text == p.en) return p.zh;
    }
    return text;
}

const char* tr(const char* en) {
    return localize(en).data();
}

}  // namespace grp::i18n
