# EasyArchiver

一个 Windows 桌面压缩解压工具，编译产物是**单个 exe**，双击即可用，不需要安装、不依赖 Qt 运行库和 7z.dll。

- **通用版**（启动默认形态）：不限格式、功能完整（ZIP / 7Z / TAR / GZ / BZ2 / XZ / RAR 等）
- **定制版**：只处理指定后缀的压缩包（默认 `.fwpkg`，内容为 7z 格式），界面精简，适合直接交付给客户

---

## 1. 直接使用

```
dist/EasyArchiver.exe
```

- 拖文件夹到窗口 → 压缩
- 拖压缩包到窗口 → 解压
- 双击压缩包 → 解压对话框
- 右键 → 压缩 / 解压到当前文件夹 / 查看内容 / 测试 / 删除 / 重命名 / 属性

常用快捷键：

| 按键 | 作用 |
| --- | --- |
| 回车 / 双击 | 进入文件夹，或打开压缩包 |
| Backspace | 上一级目录 |
| Delete | 删除选中项（默认进回收站） |
| F5 | 刷新 |
| Ctrl + Shift + G | 唤出指令输入条（输入 gen / cus 切换版本） |

**切换定制版 / 通用版（启动默认通用版）**

- 启动形态由配置 `edition.default` 决定，出厂是 `"general"`；切换只在当前会话有效，**重启后回到默认形态**（不写注册表，避免上次状态残留）
- 菜单：「更多」→「切换到通用版」/「切换到定制版」，菜单文本会随当前形态自动变化
- 隐藏指令：按 `Ctrl+Shift+G` 唤出指令输入条，输入 `gen` 回车进通用版，输入 `cus` 回车回定制版（`Esc` 取消，输错提示"指令无效"）
- 指令输入条是独立输入框，不受列表键盘搜索、输入法或焦点位置影响
- 配置里 `"edition": { "allowUnlock": false }` 时锁死为定制版：菜单项隐藏、指令也失效

---

## 2. 定制（不用改代码，也不用重新编译）

配置有两层，后一层覆盖前一层：

1. 编译进 exe 的 `res/appconfig.json`（出厂默认）
2. **exe 同目录**下的 `appconfig.json`（现场覆盖，改完重启即可生效）

```jsonc
{
  "product": {
    "name": "EasyArchiver",        // 产品名（标题栏 / 关于）
    "company": "YIHENG",           // 公司名（关于对话框、配置与数据目录）
    "version": "1.0.0",
    "windowTitle": "EasyArchiver 压缩工具",
    "about": "轻量压缩解压工具：拖拽文件夹即可打包，双击压缩包即可解开。"
  },
  "edition": {
    "unlockKeyword": "gen",        // 指令输入框里输这个解锁通用版
    "lockKeyword": "cus",          // 指令输入框里输这个回到定制版
    "allowUnlock": true,           // false = 锁死定制版，菜单和指令都失效
    "default": "general"           // 启动默认形态：general（默认）/ custom
  },
  "custom": {
    "extension": ".fwpkg",         // 定制版只认这个后缀
    "format": "7z",                // 对应 bit7z 格式：zip / 7z / tar / gz / bz2 / xz
                                   // 即"后缀是 .fwpkg、内容其实是 7z 包"
    "allowPassword": false,        // 定制版是否允许设密码
    "allowFormatChoice": false,    // 定制版是否允许选格式
    "allowUpdate": false,          // 定制版是否允许追加到已有压缩包
    "maxItems": 0                  // 预留：单次最多条目数（0 = 不限）
  },
  "general": {
    "formats": ["zip", "7z", "tar", "gz", "bz2", "xz"]   // 通用版可创建的格式
  },
  "behavior": {
    "extractToSubfolder": true,    // 解压默认建同名子目录
    "openFolderAfterExtract": true,// 完成后打开目录（对话框里可临时改）
    "deleteToRecycleBin": true,
    "showHiddenFiles": false,
    "askBeforeOverwrite": true,
    "compressionThreads": 0       // 压缩线程数：0 = 自动（逻辑核数），N = 固定，1 = 单线程
  },
  "ui": {
    "accent": "#2F6FEB",           // 主题色
    "fontFamily": "Microsoft YaHei UI",
    "fontSize": 9
  }
}
```

### 常见定制场景

**换成别的自家后缀**（当前出厂值就是 `.fwpkg` + `7z`）

```json
{ "custom": { "extension": ".qlpkg", "format": "zip" } }
```

`extension` 只决定认哪个后缀、存成什么名字；`format` 决定真实压缩格式。两者可以任意组合，解压时 7-Zip 按内容自动识别。

**换品牌**：改 `product.windowTitle`、`product.name`、`ui.accent` 即可；exe 图标用 `res/app.ico`，替换后重新编译。

**彻底锁死成定制版**：`"edition": { "allowUnlock": false }`，隐藏指令也会失效（界面本来就没有切换入口）。

**客户拿到 exe 打开即定制版**：`"edition": { "default": "custom" }`，不用敲指令，启动就是定制形态。

---

## 3. 功能清单

- 文件浏览器：快速访问、驱动盘、路径下拉、当前目录搜索、双击进入、回收站删除、重命名、属性；打开大文件夹时显示加载遮罩（不卡界面）
- 多选：压缩（工具栏 / 右键菜单 / 拖拽）都把**选中的全部文件**打进同一个压缩包，右键「删除 / 复制路径」同样作用于整个选中集合
- 压缩：多选/多文件夹混合打包、格式、压缩级别（0-9）、**线程数（自动/1/2/4/8/16/32，仅通用版可选）**、密码、追加到已有压缩包、完成后打开目录
- 解压：目标目录、同名子目录、覆盖/跳过/保留两者、密码、批量解压
- 压缩包信息：条目表（名称/大小/压缩后/CRC）、筛选、排序
- 进度窗口：百分比、速度、已用/剩余时间、已处理/总大小、压缩后大小、压缩率、**后台运行 / 取消**；后台运行后点状态栏进度条即可重新打开（关闭按钮 X 也等同转后台，不会中断任务）
- 拖拽：整窗拖放，自动判断这次是压缩还是解压
- 命令行（运维排障用）：
  - `EasyArchiver.exe --selftest` 压缩/读取/解压往返自检
  - `EasyArchiver.exe --unicode-probe` 中文 / emoji / 生僻字文件名与密码矩阵自检
  - `EasyArchiver.exe --compress out.zip <路径...>`
  - `EasyArchiver.exe --extract a.zip <目录>`
  - `EasyArchiver.exe --uiprobe <目录>` 把各界面渲染成 png（无桌面环境核对版式用）
  - `EasyArchiver.exe --refresh-probe` 目录加载 / 刷新耗时探针（时间线输出）
  - `EasyArchiver.exe --speed-probe` 单线程 / 多线程压缩解压耗时对比探针

---

## 4. 目录结构

```
EasyArchiver/
├─ src/
│  ├─ main.cpp                       程序入口 / CLI / 自检 / 界面渲染探针
│  ├─ mainwindow.cpp/.h              主窗口（工具栏、导航、侧边栏、文件树、拖拽、加载遮罩）
│  ├─ Common/
│  │  ├─ appconfig.cpp/.h            配置与形态（定制版/通用版）
│  │  ├─ archivetypes.cpp/.h         bit7z 格式映射、后缀识别
│  │  ├─ archivemetadata.cpp/.h      ReadArchive 文本 → 结构化
│  │  ├─ archivercall.h              CEasyArchiver 重载消歧
│  │  ├─ bootstrap.cpp/.h            7z.dll 释放、控制台挂接
│  │  ├─ iconfactory.cpp/.h          QPainter 矢量图标（无图片资源依赖）
│  │  ├─ theme.cpp/.h                全局样式表
│  │  └─ formatutils.h               字节/时间/速度格式化
│  ├─ SevenzipArchiver/
│  │  ├─ easyarchiver.cpp/.h         ★ 原有封装（接口未改动）
│  │  ├─ archiverprogress.cpp/.h     进度/取消/压缩级别钩子
│  │  ├─ archivetask.h               任务与进度结构
│  │  ├─ archiveservice.cpp/.h       任务队列 + 工作线程
│  │  └─ sevenzipcoreexecworker.cpp/.h  真正的压缩/解压/合并实现
│  └─ dialog/                        压缩、解压、信息、进度窗口
├─ res/
│  ├─ appconfig.json                 出厂配置
│  ├─ app.ico                        exe 图标
│  └─ bin/7z.dll                     打进 qrc，运行时释放
├─ thrid_party/bit7z/                bit7z 4.1.0 头文件与库（含 /MT、/MD 版本）
└─ tools/
   ├─ env.bat                        MSVC + Windows SDK + 静态 Qt 环境
   ├─ build_bit7z.bat                用本机工具集重编 bit7z（mt / md 两种运行库）
   ├─ build_bit7z_mt.bat             等价于 build_bit7z.bat "" mt（兼容旧命令）
   ├─ build_static.bat               出单文件 exe          -> dist\
   ├─ build_dynamic.bat              动态 Qt 的快速调试构建 -> dist_shared\
   └─ patches/bit7z-extension-utf8.patch  bit7z 中文条目名编码修复补丁
```

---

## 5. 构建

### 依赖
- Visual Studio 2022（MSVC 14.44）
- Qt **6.8.3 静态版**（`-static -static-runtime`，只需 qtbase；）
- bit7z 4.1.0 源码，需先应用 `tools/patches/bit7z-extension-utf8.patch`

### 步骤

```bat
rem 1) 用本机工具集重编 bit7z 的两份库
rem    mt -> bit7z_mt.lib（静态 Qt 用，/MT）
rem    md -> bit7z_md.lib（动态 Qt 用，/MD）
tools\build_bit7z.bat "" mt
tools\build_bit7z.bat "" md

rem 2) 编出单文件 exe
tools\build_static.bat

rem 产物：dist\EasyArchiver.exe
```

> **发布前同步版本号**：exe 文件属性里的版本来自 `EasyArchiver.pro` 的 `VERSION`（如 `1.0.0.0`），关于/标题栏/`--version` 来自 `res/appconfig.json` 的 `product.version`（如 `1.0.0`）；公司名同理：`.pro` 的 `QMAKE_TARGET_COMPANY` 与配置的 `product.company` 一起改。注意 `QMAKE_TARGET_DESCRIPTION` 目前用 ASCII（rc 编译器按 ANSI 解 UTF-8 会把中文描述弄成乱码）。

日常调试可以用动态 Qt 快速构建：`tools\build_dynamic.bat`，产物在 `dist_shared\EasyArchiver.exe`（需要 Qt DLL，不会覆盖 `dist\` 里的交付版）。

> **为什么必须重编 bit7z**
> - 原始 `bit7z.lib` 是 `/MD`，与 `-static-runtime` 的 Qt 混链会触发 LNK2038 或运行期双堆崩溃；
> - 原始 `bit7z.lib` 还是用 VS2026(19.51) 的 STL 编的，在 VS2022(14.44) 下链接动态版会报 `__std_find_first_not_of_trivial_pos_1` 之类的未解析符号。
>
> 所以静态构建用 `bit7z_mt.lib`，动态构建用 `bit7z_md.lib`，都由 `tools\build_bit7z.bat` 用本机同一套工具集编译。

---

## 6. 注意事项与已知限制

**解压为什么先落到临时目录**：`CEasyArchiver::Extract()` 使用 bit7z 默认覆盖策略，目标已存在同名文件会直接抛异常。为了支持「覆盖 / 跳过 / 保留两者」，解压先进入目标目录下的隐藏临时目录（同卷，移动是秒级），再按策略合并，最后清理。

**刷新为什么是整目录重扫**：`QFileSystemModel::setRootPath()` 对同一路径会直接 return（不重扫也不发 `directoryLoaded`），所以刷新时先用空前缀（驱动器列表，成本极低）过渡再切回，强制重新列举。刷新耗时 ≈ 首次打开该目录的列举耗时；不要切父目录过渡——父目录也会被整个重扫，大父目录下会白白多出几百毫秒到几秒。

**追加模式的限制**：`CEasyArchiver::Compress(ModifyMode::Append, ...)` 内部走 `compressFiles`，bit7z 会忽略目录，所以追加只支持文件；UI 里选到文件夹会明确报错。

**bit7z 源码补丁**：`BitArchiveItem::extension()` 把 UTF-8 条目名直接交给 `std::filesystem::path`，MSVC 下会按系统 ANSI 代码页解码，遇到凑不成 GBK 的中文名（如 `普通文件.txt`）会在「查看内容 / 测试压缩包」时抛 `system_error 1113`。补丁改用 `tstringToPath()`，放在 `tools/patches/bit7z-extension-utf8.patch`，`tools/build_bit7z.bat` 会检查是否已应用。压缩、解压、emoji/生僻字文件名均已覆盖在 `--unicode-probe` 自检矩阵里。

**多线程压缩**：bit7z 的 `setThreadsCount` 下发为 7z.dll 的 `mt` 属性；线程数优先级：任务（通用版对话框下拉）→ 配置 `behavior.compressionThreads` → 自动（逻辑核数，上限 64）。实测 16 MB 文本、20 核：zip 2216→596 ms（3.7x），7z / `.fwpkg` 6218→3997 ms（1.55x，受 LZMA2 块并行度限制），压缩包大小不变。**解压保持单线程**（bit7z 解压侧无线程接口，7z.dll 解压本身是单线程且很快，16 MB 约 100 ms）。可用 `--speed-probe` 在换 7z.dll 版本后复测。

**ZIP 密码限制**：7-Zip 的 ZIP 加密只支持 ASCII 可打印字符（非 ASCII 密码会创建失败），对话框会提前拦截并提示改用 7Z 格式；7Z / `.fwpkg` 支持中文与 emoji 密码。

**7z.dll**：首次运行从 exe 资源释放到 `%LOCALAPPDATA%\YIHENG\EasyArchiver\7z-<内容哈希>.dll`；若 exe 旁边存在 `7z.dll` 则优先用外部的（方便现场换 7-Zip 版本）。

**加密包**：需要密码时会提示，并回填到解压对话框。