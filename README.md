# Phigros Next

面向 **Phigros 4.1.0 / 4.2.0 arm64** 的独立 LSPosed / Vector 后端与 Jetpack Compose + MIUIX 液态玻璃控制端。

> 使用前请务必阅读 [DISCLAIMER.md](DISCLAIMER.md) 中的免责声明与合规使用边界。

## v1.0.6 更新内容

- **自动游玩引擎重写为「真实触摸代打」**：引擎不再自己造判定，只决定**手指何时落下**。判定由游戏自己的 `ClickControl.Judge` / `DragControl.Judge` / `FlickControl.Judge` / `HoldControl.Judge` 用**真实关卡时钟**完成，命中粒子、长条拖尾、命中音效、Early/Late 计数与分数全部由游戏产生，四者不可能再互相矛盾。
  - 判定窗口直接取自游戏：`JudgeControl.PerfectTimeRange` / `GoodTimeRange` / `BadTimeRange`（判定类 `+0xb8` 的 `+4` / `+8` / `+0xc`），按每个判定带的中点安排落点，并预留 `30% × Perfect 窗口` 的帧抖动余量。
- **修复「全 AP 却出现 Bad」**：旧引擎在 `perfect_hook` 里直接调用 `bad_original()`，Bad 与「是否按早」毫无关系。现在只有手指真的落在 Good 窗口之外才会判成 Bad——这正是正常游玩里 Bad 的唯一来源。
- **彻底移除时钟篡改与强制改判**：删掉 `progress+0x90`（关卡时钟）写入与 `auto_force_judge_override` 强制改判通路；反汇编核对新版 `auto_run_judge` 中对 `+0x90` 的写入为 **0 次**。
- **自定义判定规则改为「落点」而非「改判」**：16 条区段 / 特定音符规则照旧，但语义变成「让手指按早或按晚到对应判定带」——`Perfect` 落在音符时刻，`Early/Late Good` 落在 Good 带，`Bad` 落在 Bad 带的早侧，`Miss` 则完全不按、由游戏自然判 Miss。
- **保留原有全部能力**：All AP / 目标分数 / 目标 ACC 三种模式、防真机误触拦截、分数保底护航、皮肤命中特效均不变。

> 说明：本次改动为 native 引擎重写，`auto_run_judge` 二进制体积由旧版 110,016 字节变为 109,752 字节；无真机可测环境（`adb` 无连接设备），行为验证以反汇编核对与逻辑推演为准。

## v1.0.5 更新内容

- **适配 Phigros 4.2.0 (Build 163)**：重新推导玩法钩子与皮肤 / 自制章节引擎的全部偏移（`ScoreControl` / `LevelResultInfo` 等字段布局经核验与 4.1.0 一致），同时保留 4.1.0 (161) 支持，运行时按装机版本自动选择偏移表与数据资产。
- **曲库适配 4.2.0**：新增 `Rizline` 精选集章节与 `Written Lines` / `Pierrot Fixer` / `Never Say Goodbye` 三首新曲（共 10 张新谱），全量曲库更新至 1082 张谱面（`chart-catalog-420.tsv`）。
- **收藏品库适配 4.2.0**：全解锁 / 全 AP 模板（`all-ap-420.xml`）补齐新曲绘解锁；经逐字节核验，4.2.0 未新增收藏品 / 头像 / 章节解锁旗标，原有 320 收藏品、109 头像保持不变。
- **实时曲库提取器适配 4.2.0**：`level0` 歌曲尾部由 24 字节增至 28 字节，提取器按版本自适应，并新增 `Rizline` 章节标题映射。

## v1.0.4 更新内容

- **迁移至现代 libxposed API 101**：改用 `io.github.libxposed:api:101.0.1` 与 `service:101.0.0`，补齐 `META-INF/xposed/*` 描述文件并使用 `RemotePreferences` 同步设置，消除 Vector / LSPosed 的旧版 API 弃用提示。
- **重写渐进式分数保底护航**：在目标分上方 `min(30% × 剩余分, 200000)` 缓冲带内按二次曲线软救；高于缓冲带零干预、软救中 Good 保持 Good、仅在理论上限跌破保底时才 100% 硬救，避免低保底分误触发成 FC 保护。
- **保底滑块扩展与版本对齐**：游戏内分数保底滑块范围扩展至 `0~1000000`（步长 `5000`），并统一 About、设备诊断与游戏内状态栏显示为 `v1.0.4 (Build 5)`。

## v1.0.3 更新内容

- **修复自制谱长条判定特效过密**：Phigros 4.1.0 的 Hold 判定特效节奏由判定线 `bpm` 决定（`HoldControl.NoteMove` 里 `60 / bpm × 0.5`，即每 `30 / bpm` 秒生成一次拖尾粒子）。转换器此前写入的是 `bpm × 4`，间隔被缩短到四分之一，自制谱的长条拖尾因此比官谱密约 4 倍。现在写入真实 bpm（限幅 30~240，与官谱实测 100~210 一致），间隔回到官谱水平，并提升转换缓存版本号使旧缓存自动重建。
- **修复「分数保底」兜不住目标分**：旧逻辑把保底分当成「每个音符的比例」估算，且忽略了 `100000 × maxCombo / N` 的连击项，结算分数仍可能低于设定值。现在按 Phigros 真实公式 `900000 × acc + 100000 × maxCombo / N` 判断：手里的 Perfect 不够托住保底时才把 Bad/Miss 救成 Perfect，够了就只救成 Good，必要时也允许 Good 升 Perfect。保底不可达时取理论最优，不假称达标。
- **修复 FC 保护反而不 FC**：旧实现用「本次判定之前」的快照恢复 `is_fc`，一旦整局都是被救回来的 Bad/Miss，标志位会一直为 0。现在 FC / Phi 线直接由判定计数推导（蓝线 = 无 Bad 且无 Miss，金线 = 全 Perfect），与结算页口径一致，同时补上 `maxCombo` 快照用于恢复连击。
- **修复「判定规则选 Good 时永远判晚」**：普通 Good 的偏移原先硬编码为 `+0.12s`。现在改为独立随机流上的 50/50 早晚（早/晚 Good 规则仍固定方向），并按音符缓存方向，保证实际命中与记录的 Early/Late 一致；该随机流与「随机位置」规则所用的随机数完全隔离，不会改变它会挑哪些音符。

## v1.0.2 更新内容

- **修复判定规则「保存后消失」**：在游戏内浮窗添加的自定义判定规则，之前只写进了游戏进程的私有配置，重新读取时没有同步回来，导致规则看不见（但实际仍然生效），并且再添加一条保存会覆盖掉原有的规则。现在判定规则与其它游戏内设置一样会被正确读取与合并。
- **修复自制谱音频偶发闪退**：章节数据重置时已释放的音频缓冲没有清空指针，后续再次写入同一首歌会重复释放同一块内存。现在释放后立即置空。
- **修复游戏内偶发卡死**：游戏主线程与后台同步线程共用一把锁，而主线程在持锁状态下创建 Unity 纹理与精灵（耗时操作），会被后台线程阻塞。现在改为「锁内只读取数据、锁外创建 Unity 对象」，主线程不再等待后台锁。
- **降低内存峰值**：预解码音频改为由原生层直接读取 `.pnxp` 文件，不再让整份文件（单曲约 22 MB）在 Java 堆上同时存在两份副本；同时开启 `largeHeap`，放宽 256 MB 堆上限。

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

- 目标游戏：`com.PigeonGames.Phigros` `arm64-v8a`；已适配 `4.1.0`（`versionCode 161`）与 `4.2.0`（`versionCode 163`），按装机版本自动选择
- 未适配的游戏版本会被明确拒绝（不装钩、不改内存），About 与日志里会写“该版本尚未适配”
- 框架要求：LSPosed / Vector（Android 8.0 - 16，需勾选 `Phigros` 为作用域）

## 适配新的游戏版本

游戏每次大版本更新都会重排 `libil2cpp.so` 里的函数地址，所以新版本需要重新推导偏移。整个过程由一条命令完成，不需要人工逆向：

```bash
python tools/adapt_version.py --apk /path/to/Phigros-<新版本>.apk
```

它会：

1. 从 APK 里取出 `lib/arm64-v8a/libil2cpp.so` 与 `global-metadata.dat`；
2. 重新生成 `assets/offsets-<versionCode>.tsv`（方法 RVA + 字段偏移，全部由该版本的
   `Il2CppCodeRegistration` / `Il2CppMetadataRegistration` 推导）；
3. 定位 9 个玩法钩子入口（Click/Drag/Flick/Hold 的 `Judge`、`ScoreControl` 的
   `Perfect/Good/Bad/Miss/GetLevelResultInfo`、`GameInformation.SetSongRecord`），
   并校验 RVA 确实落在代码段、地址上的 16 字节与目录一致；
4. 生成 `native/hooks_<versionCode>.h`，并把可直接粘贴的 `version_spec.h` 表项写到
   `build/adapt/<versionCode>/version_spec_entry.txt`。

拿到表项后只需两步：把它贴进 `native/version_spec.h` 的 `version_specs[]`，再把新构建加进
`Gate.java` 的 `BUILDS` 列表（附 `libil2cpp.so` 的 SHA-256），重新编译即可。

皮肤 / 自制章节引擎有一套独立的 RVA 表，新版本默认关闭（`ext_engines = 0`），玩法钩子先跑起来，
引擎偏移确认后再单独打开。

## 从源码构建

### 环境要求
- JDK 17+
- Android SDK（`compileSdk 36`）与 Android NDK（`r26` / LLVM `aarch64-linux-android26-clang`）
- Gradle 8.14+
- 依赖：Maven Central / 镜像上的 `io.github.libxposed:api:101.0.1` 与 `io.github.libxposed:service:101.0.0`

### 编译命令

```bash
gradle assembleRelease
```

输出 APK 位于 `build/outputs/apk/release/`。若未在 `local.properties` 或环境变量中配置签名密钥（`PHIGROS_KEYSTORE`），Release 构建会自动回退至 Debug 签名，方便本地直接测试。

## 联系与反馈

- 仓库主页：<https://github.com/yskzctx/phigros-next>
- 作者 QQ：`1710049463`
- 作者哔哩哔哩：[UID 3493125223876824](https://space.bilibili.com/3493125223876824)
