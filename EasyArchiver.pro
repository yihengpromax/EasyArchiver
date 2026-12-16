QT += widgets

CONFIG += c++17
CONFIG -= debug_and_release debug_and_release_target

TEMPLATE = app
TARGET   = EasyArchiver

# 静态构建 -> dist（交付用单文件）；动态构建 -> dist_shared（仅调试，避免覆盖交付物）
static {
    DESTDIR = $$PWD/dist
} else {
    DESTDIR = $$PWD/dist_shared
}

# ---------------------------------------------------------------------------
#  源文件
# ---------------------------------------------------------------------------
SOURCES += \
    $$PWD/src/main.cpp \
    $$PWD/src/mainwindow.cpp \
    $$PWD/src/Common/appconfig.cpp \
    $$PWD/src/Common/archivemetadata.cpp \
    $$PWD/src/Common/archivetypes.cpp \
    $$PWD/src/Common/bootstrap.cpp \
    $$PWD/src/Common/iconfactory.cpp \
    $$PWD/src/Common/theme.cpp \
    $$PWD/src/SevenzipArchiver/archiverprogress.cpp \
    $$PWD/src/SevenzipArchiver/archiveservice.cpp \
    $$PWD/src/SevenzipArchiver/easyarchiver.cpp \
    $$PWD/src/SevenzipArchiver/sevenzipcoreexecworker.cpp \
    $$PWD/src/dialog/archiverinfodlg.cpp \
    $$PWD/src/dialog/compressdlg.cpp \
    $$PWD/src/dialog/extractdlg.cpp \
    $$PWD/src/dialog/sevenzipcoreexecdlg.cpp

HEADERS += \
    $$PWD/src/mainwindow.h \
    $$PWD/src/Common/appconfig.h \
    $$PWD/src/Common/archivemetadata.h \
    $$PWD/src/Common/archivetypes.h \
    $$PWD/src/Common/bootstrap.h \
    $$PWD/src/Common/formatutils.h \
    $$PWD/src/Common/iconfactory.h \
    $$PWD/src/Common/theme.h \
    $$PWD/src/SevenzipArchiver/archiverprogress.h \
    $$PWD/src/SevenzipArchiver/archiveservice.h \
    $$PWD/src/SevenzipArchiver/archivetask.h \
    $$PWD/src/SevenzipArchiver/easyarchiver.h \
    $$PWD/src/SevenzipArchiver/sevenzipcoreexecworker.h \
    $$PWD/src/stdafx.h \
    $$PWD/src/dialog/archiverinfodlg.h \
    $$PWD/src/dialog/compressdlg.h \
    $$PWD/src/dialog/extractdlg.h \
    $$PWD/src/dialog/sevenzipcoreexecdlg.h

RESOURCES += $$PWD/res.qrc

# ---------------------------------------------------------------------------
#  编译选项
# ---------------------------------------------------------------------------
INCLUDEPATH += $$PWD/src $$PWD/src/SevenzipArchiver $$PWD/thrid_party/bit7z/include

DEFINES += BIT7Z_DETECT_FROM_EXTENSION UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX

win32-msvc* {
    QMAKE_CXXFLAGS += /utf-8
}

# ---------------------------------------------------------------------------
#  bit7z
#    动态 Qt 构建：使用 bit7z.lib（/MD）
#    静态 Qt 构建：使用 bit7z_mt.lib（/MT，由 tools/build_bit7z_mt.bat 生成）
# ---------------------------------------------------------------------------
static {
    LIBS += -L$$PWD/thrid_party/bit7z/lib/x64/Release -lbit7z_mt
    # 静态构建下平台/风格/图标插件需要显式打进来（qmake 通常已处理，写全更保险）
    QTPLUGIN += qwindows qmodernwindowsstyle qico
} else {
    CONFIG(debug, debug|release) {
        LIBS += -L$$PWD/thrid_party/bit7z/lib/x64/Debug -lbit7z
    } else {
        # 原始 bit7z.lib 是 VS2026(19.51) 工具集编的，用本机 14.44 链接会缺 __std_* 符号；
        # 这里改用同工具集重编的 /MD 版本（tools\build_bit7z.bat "" md 生成）
        LIBS += -L$$PWD/thrid_party/bit7z/lib/x64/Release -lbit7z_md
    }
}

# bit7z 依赖：不带上这三个库会报未解析符号
LIBS += -lOleAut32 -lUser32 -lShell32

# ---------------------------------------------------------------------------
#  Windows 可执行文件信息
# ---------------------------------------------------------------------------
VERSION = 1.0.0.0
RC_ICONS = $$PWD/res/app.ico
QMAKE_TARGET_PRODUCT     = EasyArchiver
QMAKE_TARGET_DESCRIPTION = "EasyArchiver 2026"
QMAKE_TARGET_COMPANY     = YIHENG
QMAKE_TARGET_COPYRIGHT   = "Copyright (C) 2026 YIHENG"

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
