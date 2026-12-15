#ifndef ARCHIVERPROGRESS_H
#define ARCHIVERPROGRESS_H

#include <cstdint>
#include <functional>
#include <string>

#include "bitcompressionlevel.hpp"

/*!
 * \brief 压缩/解压会话钩子（进度 + 参数）
 *
 * CEasyArchiver 的对外接口是锁定的（签名不允许改动），但它内部使用的 bit7z
 * 处理器支持 setProgressCallback / setTotalCallback / setFileCallback /
 * setCompressionLevel / setThreadsCount。为了在不改任何函数签名的前提下拿到
 * 进度、取消、总量、当前文件、压缩级别，这里放一个进程级会话通道：
 *
 *   EasyArcProgress::Begin(progressHandler)   // 必填，返回 false 即中止
 *   EasyArcProgress::SetTotalHandler(...)     // 解压时 7-Zip 会给出总字节
 *   EasyArcProgress::SetFileHandler(...)      // 当前处理的文件名
 *   EasyArcProgress::SetOptions({level, ...}) // 压缩级别 / 线程数
 *   EasyArcProgress::End()
 *
 * 未调用 Begin() 时 Bind*() 什么都不做，行为与原始实现完全一致。
 */
namespace EasyArcProgress
{
    using ProgressHandler = std::function<bool(std::uint64_t processedBytes)>;
    using TotalHandler    = std::function<void(std::uint64_t totalBytes)>;
    using FileHandler     = std::function<void(const std::string& utf8Name)>;

    struct Options
    {
        int compressionLevel = -1;  // -1 = 不干预；0-9 对应 7-Zip 压缩级别
        int threads = 0;            // 0 = 交给 7-Zip 决定
    };

    void Begin(ProgressHandler handler);
    void End();
    bool Active();

    void SetTotalHandler(TotalHandler handler);
    void SetFileHandler(FileHandler handler);
    void SetOptions(const Options& options);

    bool Report(std::uint64_t processedBytes);
    void NotifyTotal(std::uint64_t totalBytes);
    void NotifyFile(const std::string& utf8Name);
    Options CurrentOptions();

    template <typename THandler>
    inline void BindCommon(THandler& handler)
    {
        if (!Active())
            return;

        handler.setProgressCallback([](std::uint64_t processed) { return Report(processed); });
        handler.setTotalCallback([](std::uint64_t total) { NotifyTotal(total); });
        handler.setFileCallback([](const std::string& name) { NotifyFile(name); });
    }

    //! 解压器：进度 / 总量 / 当前文件
    template <typename TExtractor>
    inline void BindExtractor(TExtractor& extractor)
    {
        BindCommon(extractor);
    }

    //! 压缩器：进度 / 总量 / 当前文件 + 压缩级别 + 线程数
    template <typename TCompressor>
    inline void BindCompressor(TCompressor& compressor)
    {
        if (!Active())
            return;

        BindCommon(compressor);

        const Options options = CurrentOptions();
        if (options.threads > 0)
            compressor.setThreadsCount(static_cast<std::uint32_t>(options.threads));

        if (options.compressionLevel >= 0)
        {
            const int level = options.compressionLevel;
            bit7z::BitCompressionLevel bitLevel = bit7z::BitCompressionLevel::Normal;
            if (level <= 0)       bitLevel = bit7z::BitCompressionLevel::None;
            else if (level <= 2)  bitLevel = bit7z::BitCompressionLevel::Fastest;
            else if (level <= 4)  bitLevel = bit7z::BitCompressionLevel::Fast;
            else if (level <= 6)  bitLevel = bit7z::BitCompressionLevel::Normal;
            else if (level <= 8)  bitLevel = bit7z::BitCompressionLevel::Max;
            else                  bitLevel = bit7z::BitCompressionLevel::Ultra;

            compressor.setCompressionLevel(bitLevel);
        }
    }
}

#endif // ARCHIVERPROGRESS_H
