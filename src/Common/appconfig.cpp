#include "appconfig.h"
#include "archivetypes.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>

namespace {

constexpr auto kOrgName = "YH";

QString ReadTextFile(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

QString NormalizeExtension(const QString& ext)
{
    QString e = ext.trimmed().toLower();
    if (e.isEmpty())
        return {};
    if (!e.startsWith('.'))
        e.prepend('.');
    return e;
}

} // namespace

AppConfig& AppConfig::Instance()
{
    static AppConfig s_instance;
    return s_instance;
}

AppConfig::AppConfig()
{
    SetDefaults();
}

void AppConfig::SetDefaults()
{
    productName = QStringLiteral("EasyArchiver");
    company     = QStringLiteral("YH");
    version     = QStringLiteral("1.0.0");
    windowTitle = QStringLiteral("EasyArchiver");
    aboutText   = QStringLiteral("轻量压缩解压工具");

    unlockKeyword = QStringLiteral("general");
    lockKeyword   = QStringLiteral("custom");
    allowUnlock   = true;

    customExtension         = QStringLiteral(".zip");
    customFormat            = QStringLiteral("zip");
    customAllowPassword     = false;
    customAllowFormatChoice = false;
    customAllowUpdate       = false;
    customMaxItems          = 0;

    generalFormats = { QStringLiteral("zip"), QStringLiteral("7z"), QStringLiteral("tar"),
                       QStringLiteral("gz"),  QStringLiteral("bz2"), QStringLiteral("xz") };

    extractToSubfolder     = true;
    openFolderAfterExtract = true;
    deleteToRecycleBin     = true;
    showHiddenFiles        = false;
    askBeforeOverwrite     = true;

    accentColor = QStringLiteral("#2F6FEB");
    fontFamily  = QStringLiteral("Microsoft YaHei UI");
    fontSize    = 9;

    edition = Edition::Custom;
}

void AppConfig::Load()
{
    AppConfig& cfg = Instance();
    cfg.SetDefaults();

    // 1) 内置默认配置
    const QString builtin = ReadTextFile(QStringLiteral(":/config/appconfig.json"));
    if (!builtin.isEmpty())
    {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(builtin.toUtf8(), &err);
        if (err.error == QJsonParseError::NoError && doc.isObject())
            cfg.ApplyJson(doc.object());
    }

    // 2) 现场覆盖配置（便于给不同客户出同一条产线版本）
    const QString external = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("appconfig.json"));
    if (QFileInfo::exists(external))
    {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(ReadTextFile(external).toUtf8(), &err);
        if (err.error == QJsonParseError::NoError && doc.isObject())
            cfg.ApplyJson(doc.object());
    }

    cfg.customExtension = NormalizeExtension(cfg.customExtension);
    if (cfg.customExtension.isEmpty())
        cfg.customExtension = QStringLiteral(".zip");

    cfg.LoadUserState();
}

void AppConfig::ApplyJson(const QJsonObject& root)
{
    const auto str = [&root](const char* section, const char* key, QString& out) {
        const QJsonObject s = root.value(QLatin1String(section)).toObject();
        if (s.contains(QLatin1String(key)) && s.value(QLatin1String(key)).isString())
            out = s.value(QLatin1String(key)).toString();
    };
    const auto num = [&root](const char* section, const char* key, int& out) {
        const QJsonObject s = root.value(QLatin1String(section)).toObject();
        if (s.contains(QLatin1String(key)) && s.value(QLatin1String(key)).isDouble())
            out = s.value(QLatin1String(key)).toInt();
    };
    const auto flag = [&root](const char* section, const char* key, bool& out) {
        const QJsonObject s = root.value(QLatin1String(section)).toObject();
        if (s.contains(QLatin1String(key)) && s.value(QLatin1String(key)).isBool())
            out = s.value(QLatin1String(key)).toBool();
    };

    str("product", "name", productName);
    str("product", "company", company);
    str("product", "version", version);
    str("product", "windowTitle", windowTitle);
    str("product", "about", aboutText);

    str("edition", "unlockKeyword", unlockKeyword);
    str("edition", "lockKeyword", lockKeyword);
    flag("edition", "allowUnlock", allowUnlock);

    str("custom", "extension", customExtension);
    str("custom", "format", customFormat);
    flag("custom", "allowPassword", customAllowPassword);
    flag("custom", "allowFormatChoice", customAllowFormatChoice);
    flag("custom", "allowUpdate", customAllowUpdate);
    num("custom", "maxItems", customMaxItems);

    {
        const QJsonObject g = root.value(QStringLiteral("general")).toObject();
        if (g.contains(QStringLiteral("formats")) && g.value(QStringLiteral("formats")).isArray())
        {
            QStringList list;
            for (const QJsonValue& v : g.value(QStringLiteral("formats")).toArray())
            {
                const QString key = v.toString().trimmed().toLower();
                if (ArchiveTypes::IsCreatable(key))
                    list << key;
            }
            if (!list.isEmpty())
                generalFormats = list;
        }
    }

    flag("behavior", "extractToSubfolder", extractToSubfolder);
    flag("behavior", "openFolderAfterExtract", openFolderAfterExtract);
    flag("behavior", "deleteToRecycleBin", deleteToRecycleBin);
    flag("behavior", "showHiddenFiles", showHiddenFiles);
    flag("behavior", "askBeforeOverwrite", askBeforeOverwrite);

    str("ui", "accent", accentColor);
    str("ui", "fontFamily", fontFamily);
    num("ui", "fontSize", fontSize);
}

void AppConfig::LoadUserState()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, company, productName);
    const QString mode = settings.value(QStringLiteral("edition/mode"), QStringLiteral("custom")).toString();
    edition = (mode.compare(QStringLiteral("general"), Qt::CaseInsensitive) == 0 && allowUnlock)
                  ? Edition::General
                  : Edition::Custom;
}

void AppConfig::SaveUserState() const
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, company, productName);
    settings.setValue(QStringLiteral("edition/mode"),
                      edition == Edition::General ? QStringLiteral("general") : QStringLiteral("custom"));
}

void AppConfig::SetEdition(Edition e, bool persist)
{
    if (!allowUnlock)
        e = Edition::Custom;
    if (edition == e)
        return;

    edition = e;
    if (persist)
        SaveUserState();
}

QString AppConfig::ActiveExtension() const
{
    if (IsGeneral())
        return QStringLiteral(".zip"); // 通用版默认 zip，但允许在对话框里改

    return customExtension;
}

QString AppConfig::ActiveFormatKey() const
{
    if (IsGeneral())
        return generalFormats.value(0, QStringLiteral("zip"));

    return customFormat.isEmpty() ? QStringLiteral("zip") : customFormat;
}

QStringList AppConfig::SupportedFormats() const
{
    if (IsGeneral())
        return generalFormats;

    return QStringList{ ActiveFormatKey() };
}

bool AppConfig::AcceptsArchive(const QString& path) const
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix.isEmpty())
        return false;

    if (IsGeneral())
        return ArchiveTypes::IsKnownExtension(suffix);

    return QStringLiteral(".") + suffix == customExtension;
}

QStringList AppConfig::ArchiveNameFilters() const
{
    if (!IsGeneral())
        return QStringList{ QStringLiteral("*%1").arg(customExtension) };

    QStringList filters;
    for (const QString& ext : ArchiveTypes::KnownExtensions())
        filters << QStringLiteral("*.") + ext;
    return filters;
}

QString AppConfig::AppDataDir() const
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    QString dir = QDir(base).filePath(company + QLatin1Char('/') + productName);
    QDir().mkpath(dir);
    return dir;
}
