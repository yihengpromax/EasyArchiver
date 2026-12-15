#ifndef BOOTSTRAP_H
#define BOOTSTRAP_H

#include <QString>

/*!
 * \brief 运行期准备（7z.dll、控制台等）
 *
 * 单文件发布要求：7z.dll 被编译进 exe 资源，首次运行时释放到用户数据目录，
 * 之后直接复用。若 exe 旁边存在 7z.dll，则优先使用外部文件，
 * 方便现场替换 7-Zip 版本。
 */
namespace Bootstrap
{
    //! 返回可用的 7z.dll 绝对路径；失败返回空字符串
    QString EnsureSevenZipLibrary();

    //! GUI 子系统下把 stdout 接回调用者的控制台（CLI 模式用）
    void AttachParentConsole();
}

#endif // BOOTSTRAP_H
