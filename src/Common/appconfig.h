#ifndef APPCONFIG_H
#define APPCONFIG_H

#include <QString>
#include <QStringList>

/*!
 * \brief 版本形态
 *
 * Custom  : 定制版，只处理指定后缀的压缩包（客户交付形态）
 * General : 通用版，不限格式，功能完整（通过隐藏指令解锁）
 */
enum class Edition
{
    Custom,
    General
};

/*!
 * \brief 全局配置
 *
 * 配置来源优先级（后者覆盖前者）：
 *   1. 编译进 exe 的 :/config/appconfig.json
 *   2. exe 同目录下的 appconfig.json（现场改配置，免重新编译）
 *
 * 形态切换（gen / cus / 菜单）只在当前会话生效，每次启动都回到
 * edition.default 指定的默认形态（默认 general）。
 */
class AppConfig
{
public:
    static AppConfig& Instance();
    static void Load();

    // ---------------------------------------------------------------- 产品信息
    QString productName;      // 产品名（标题栏 / 关于）
    QString company;          // 公司名（注册表 / 数据目录）
    QString version;          // 版本号
    QString windowTitle;      // 窗口标题
    QString aboutText;        // 关于说明

    // ---------------------------------------------------------------- 形态
    QString unlockKeyword;    // 输入该指令解锁通用版
    QString lockKeyword;      // 输入该指令回退定制版
    bool    allowUnlock;      // 是否允许切换（部分客户需要锁死）
    QString defaultEdition;   // 启动默认形态："general"（默认）或 "custom"

    // ---------------------------------------------------------------- 定制版规则
    QString customExtension;      // 目标后缀，如 ".zip" / ".qlpkg"
    QString customFormat;         // 对应 bit7z 格式，如 "zip" / "7z"
    bool    customAllowPassword;  // 是否允许设置密码
    bool    customAllowFormatChoice; // 是否允许选择格式
    bool    customAllowUpdate;    // 是否允许追加到已有压缩包
    int     customMaxItems;       // 单次最多条目数（0 = 不限）

    // ---------------------------------------------------------------- 通用版
    QStringList generalFormats;   // 可创建格式（zip/7z/tar/gz/bz2/xz）

    // ---------------------------------------------------------------- 行为
    bool extractToSubfolder;      // 解压时默认建同名子目录
    bool openFolderAfterExtract;  // 解压完成后打开目录
    bool deleteToRecycleBin;      // 删除走回收站
    bool showHiddenFiles;         // 显示隐藏文件
    bool askBeforeOverwrite;      // 解压前询问覆盖
    int  compressionThreads;      // 压缩线程数：0 = 自动（逻辑核数），1 = 单线程

    // ---------------------------------------------------------------- 界面
    QString accentColor;
    QString fontFamily;
    int     fontSize;

    // ---------------------------------------------------------------- 运行时状态
    Edition edition = Edition::Custom;

    // ---------------------------------------------------------------- 便捷方法
    bool IsGeneral() const { return edition == Edition::General; }
    QString ActiveExtension() const;          // 当前形态下接受的压缩包后缀（含点）
    QString ActiveFormatKey() const;          // 当前形态下创建压缩包使用的格式
    QStringList SupportedFormats() const;     // 当前形态下可选择的格式
    bool AcceptsArchive(const QString& path) const;
    QStringList ArchiveNameFilters() const;   // 文件对话框过滤器
    QString AppDataDir() const;               // %LOCALAPPDATA%/公司/产品

    void SetEdition(Edition e, bool persist = true);

private:
    AppConfig();
    void SetDefaults();
    void ApplyJson(const class QJsonObject& root);
    void LoadUserState();
    void SaveUserState() const;
};

#endif // APPCONFIG_H
