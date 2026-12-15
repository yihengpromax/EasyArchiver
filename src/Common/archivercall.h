#ifndef ARCHIVERCALL_H
#define ARCHIVERCALL_H

#include <string>

#include "easyarchiver.h"

/*!
 * \brief CEasyArchiver 重载消歧
 *
 * Extract(path, outPath, pwd) 与 Extract(path, fileName, outPath, pwd) 在只传
 * 三个参数时会同时匹配（后者第四参有默认值），必须显式指定重载。
 * 这里不改接口，只做一次函数指针转型。
 */
namespace ArchiverCall
{
    using ExtractSimpleFn = bool (CEasyArchiver::*)(const std::string&, const std::string&, const std::string&);

    inline bool ExtractSimple(CEasyArchiver* archiver, const std::string& archivePath,
                              const std::string& outPath, const std::string& password)
    {
        if (!archiver)
            return false;
        return (archiver->*static_cast<ExtractSimpleFn>(&CEasyArchiver::Extract))(archivePath, outPath, password);
    }
}

#endif // ARCHIVERCALL_H
