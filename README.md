# Phigros Next

面向 **Phigros 4.1.0 arm64 (Build 161)** 的独立 LSPosed / Vector 后端与 Jetpack Compose + MIUIX 液态玻璃控制端。

> 使用前请务必阅读 [DISCLAIMER.md](DISCLAIMER.md) 中的免责声明与合规使用边界。

## v1.0.1 更新内容

- **自制谱进入不再卡顿**：音频在「保存并应用到游戏」时预先解码并缓存，进游戏直接读取，不再在游戏主线程上解码。代价是占用空间增大约 6 倍（每首约 20–50 MB）。
- **自制章节与自制谱加载更稳定**：修复启动时同步晚于游戏初始化、导致自制章节偶尔不显示的问题。
- **同步更可靠**：应用包解压改为先写临时目录、校验完整后再替换；同步失败不再破坏已有数据，并会自动重试。
- **「保存并应用到游戏」更快**：谱面转换结果按源文件缓存，源文件未变时不再重复转换；完成后弹窗明确提示保存完成或失败。
- **界面修复**：修复横屏或模拟器上弹窗按钮被裁切、无法点击的问题；封面内存占用降至原来的四分之一。

> 已知限制：物量极高的自制谱（如 25 万物量）仍无法正常游玩，卡在游戏自身的谱面解析环节。

## 核心功能

- **双端协同浮窗菜单**
  - 原生 C + Java Xposed/Vector 协同架构，支持悬浮球、音量键或通知栏快捷呼出游戏内实时菜单。
  - 支持浮窗透明度调节、手机/平板自适应排版以及配置跨进程即时同步（`XSharedPreferences` / Binder）。
- **游玩辅助与判定护航**
  - Autoplay 自动游玩：支持全 AP、指定目标分数及目标准确度（ACC）模拟。
  - 判定护航（Guard）：支持保护 AP、保护 FC、自定义保底分以及结算强改/延迟偏移。
  - 支持全局安全模式开关与多维调试日志诊断。
- **自定义 Note 皮肤包（Phira Respack）**
  - 支持导入与管理多套 `.zip` / Phira 音符皮肤包，控制端内置实时渲染舞台预览。
  - 支持定制打击特效网格尺寸与缩放、Hold 伸缩分段头尾像素、AP/FC 判定线着色及自定义打击音效。
- **自制章节与多难度 Phira 自制谱**
  - 支持新建自制章节、定制封面与简介、编辑/隐藏内置章节与曲目。
  - 支持导入 Phira（`.pez` / `.zip` / `.json`）自制谱与曲绘，支持单曲最多 4 个难度槽位（`EZ` / `HD` / `IN` / `AT`）独立管理定数（无 `17.9` 上限）、谱师及独立换谱。
  - 流式 `JsonReader` + 紧凑数组实现快速 RPE -> Format-3 转换；自制谱音频在应用时预解码，游玩时直接读取。
- **全功能存档管理与 RKS 引擎**
  - 支持读取与快照备份游戏 `PlayerPrefs` 本地存档、一键解锁全曲库/收藏品/头像、设定目标 RKS 以及导入导出 XML/JSON 存档。

## 兼容环境

- 目标游戏：`com.PigeonGames.Phigros` `4.1.0` (`versionCode = 161`, `arm64-v8a`)
- 框架要求：LSPosed / Vector（Android 8.0 - 16，需勾选 `Phigros` 为作用域）

## 从源码构建

### 环境要求
- JDK 17+
- Android SDK（`compileSdk 36`）与 Android NDK（`r26` / LLVM `aarch64-linux-android26-clang`）
- Gradle 8.14+
- 可选：`libs/api-82.jar` 或环境变量 `XPOSED_API_JAR`（未提供时默认从 `api.xposed.info` 拉取 `de.robv.android.xposed:api:82`）

### 编译命令

```bash
gradle assembleRelease
```

输出 APK 位于 `build/outputs/apk/release/`。若未在 `local.properties` 或环境变量中配置签名密钥（`PHIGROS_KEYSTORE`），Release 构建会自动回退至 Debug 签名，方便本地直接测试。

## 联系与反馈

- 仓库主页：<https://github.com/yskzctx/phigros-next>
- 作者 QQ：`1710049463`
- 作者哔哩哔哩：[UID 3493125223876824](https://space.bilibili.com/3493125223876824)
