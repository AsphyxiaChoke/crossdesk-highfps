## 2026-12-09 - Task: Android 自用版与 HTTPS OTA 重放

### What was done
从官方 `4a4723e47` 重放 Android 个人版入口、签名身份配置、更新器、隐私与许可，保留官方会话新特性及 MiniRTC gitlink。

### Testing
共享版本检查、本地化生成核验、离线许可与隐私资产生成、`git diff --check` 通过。整包编译和签名等待 CI。

### Notes
回滚点为官方 `4a4723e47`，发布前可逐提交回退。
- `apps/android/README.md`：同步个人版构建、隐私政策或源码披露。
- `apps/android/app/build.gradle`：保留官方工具链配置，应用个人包名、b11 或 JVM 测试依赖。
- `apps/android/app/src/main/AndroidManifest.xml`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementInbox.java`：移除官方公告或官方版本检测实现及对应测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementText.java`：移除官方公告或官方版本检测实现及对应测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementView.java`：移除官方公告或官方版本检测实现及对应测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateChecker.java`：移除官方公告或官方版本检测实现及对应测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/CrossDeskApplication.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MobileUi.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVersionCheck.java`：移除官方公告或官方版本检测实现及对应测试。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-de/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-es/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-fr/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-iw/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-ja/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-ko/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-pt/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-ru/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values-tr/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/res/values/strings.xml`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/gradle.properties`：保留官方工具链配置，应用个人包名、b11 或 JVM 测试依赖。
- `apps/android/licenses/OPEN_SOURCE_NOTICE.txt`：同步个人版构建、隐私政策或源码披露。
- `apps/android/native/rtc_bridge.cpp`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/native/xmake.lua`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/scripts/generate_notices.py`：同步个人版构建、隐私政策或源码披露。
- `apps/android/test/android/java/cn/crossdesk/mobile/AnnouncementInboxTest.java`：移除官方公告或官方版本检测实现及对应测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/AppUpdateCheckerTest.java`：移除官方公告或官方版本检测实现及对应测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/PrivacyConsentTest.java`：接入个人 OTA 或移除官方公告与更新专用入口。
- `apps/android/test/android/java/cn/crossdesk/mobile/RemoteVersionCheckTest.java`：移除官方公告或官方版本检测实现及对应测试。
- `localization/catalog.json`：合并并生成 Android 文案；保留其他平台资源。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateApkProvider.java`：从 b10 重放个人 OTA 实现或对应验证。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateClient.java`：从 b10 重放个人 OTA 实现或对应验证。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateInstaller.java`：从 b10 重放个人 OTA 实现或对应验证。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManager.java`：从 b10 重放个人 OTA 实现或对应验证。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManifest.java`：从 b10 重放个人 OTA 实现或对应验证。
- `apps/android/app/src/main/res/values-b+zh+Hans/app_branding.xml`：提供个人版品牌文案。
- `apps/android/app/src/main/res/values-b+zh+Hant/app_branding.xml`：提供个人版品牌文案。
- `apps/android/app/src/main/res/values/app_branding.xml`：提供个人版品牌文案。
- `apps/android/test/android/java/cn/crossdesk/mobile/PersonalUpdateInstrumentedTest.java`：从 b10 重放个人 OTA 实现或对应验证。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`：从 b10 重放个人 OTA 实现或对应验证。
- `apps/android/隐私政策.md`：同步个人版构建、隐私政策或源码披露。
- `docs/安卓自用版构建与交付.md`：同步个人版构建、隐私政策或源码披露。
- `progress.md`：追加本轮验证和回滚依据。

## 2026-12-09 - Task: 隔离 Android 个人版 CI 与 APK 验证

### What was done
独立构建并签名个人 APK，按 b10 证书固定升级身份；全平台工作流排除 Android 专线推送。

### Testing
解析两个工作流与相关 Python AST；验证官方和个人包名默认值、OTA Manifest 授权门禁及 `1.7.9-1`/`11` 版本解析。未执行 GitHub Actions。

### Notes
回滚点为前一提交 `Port the personal Android edition and HTTPS updates`。
- `.github/workflows/build-android-personal.yml`：新增个人版独立构建、测试和签名门禁。
- `.github/workflows/build.yml`：过滤 Android 专线推送。
- `apps/android/test/verify_apk.py`：按显式个人包名启用 OTA、Git 源码及 MiniRTC 校验。
- `apps/android/README.md`、`docs/安卓自用版构建与交付.md`：说明个人构建和交付入口。
- `progress.md`：记录验证和回滚点。

## 2026-12-09 - Task: Android 按设备记忆隐私屏开关

### What was done
按服务器与设备记忆经过主机确认的人工开关意图，在下次可交互会话中尝试恢复开启一次。可在设备设置清除记忆；独立于普通会话偏好。

### Testing
使用 JDK 17 和 Android SDK 36.1 的 `android.jar` 编译应用与 JVM 测试的全部 Java 源码，临时 `R.java` 只提供资源编号。JUnit 17 项通过（自用 OTA 8 项、隐私屏 9 项）；本地化检查通过。真机断连与恢复仍待复审及 CI 签名包验收。

### Notes
回滚点为前一提交 `Isolate the personal Android build and signing workflow`。
- `apps/android/README.md`：记录用户可见行为。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：绑定指定设备、保留隐私键及清除入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：用当前会话事件驱动恢复和人工确认。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RecentConnections.java`：从同一设备 profile 区分缺省、开启和关闭。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemotePrivacyScreen.java`：报告消息是否被校验和接收。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`：用显式开关意图调用会话。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-de/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-es/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-fr/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-iw/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-ja/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-ko/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-pt/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-ru/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values-tr/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/res/values/strings.xml`：新增 Android 隐私屏记忆入口文案。
- `apps/android/隐私政策.md`：披露本机保存与删除。
- `localization/catalog.json`：新增 Android 隐私屏记忆入口文案。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：跟踪已提交人工操作、有效终态和每会话自动恢复次数。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：覆盖恢复、人工确认、并发归属与设备隔离。
- `progress.md`：记录实施和验证范围。


## 2026-12-09 - Task: Android 阶段 3B 首轮终审问题修补

### What was done

- 恢复官方默认构建契约，个人配置通过显式参数进入；明确发布分支自动构建与签名、手动入口默认分支登记的区别。
- 每台设备的隐私屏自动开启偏好由用户显式管理；会话状态广播不写回，Windows 交互阶段失效后须等明确桌面报告。
- 撤回联网授权时清除个人更新缓存并撤回 URI 读权限；同步更新交付说明与隐私政策。

### Testing

- Android SDK 36.1、JDK 17、AAPT2 实际生成的两套 `R.java` 分别编译 54 份应用与 JVM 测试源码；两种配置的 18 项 JUnit 均通过。
- 本机执行版本和本地化检查、Python AST、两个 Manifest 与 16 个资源 XML、两份工作流 YAML 与 37 个 Bash 步骤、33+4 项 JNI 签名对照。AAPT2 与独立 notices 目录用于两套 APK 验证契约。正式 Gradle/NDK 编译、CI 签名和真机验证留待复审通过。
- 核对 `.gitmodules`、官方 Android 工作流、MiniRTC Git 引用与官方基线一致。

### Notes

- 回滚点 `6d6f37f443b95a9ad1853e2c5f42b51d0f522fcd`；需撤回本轮时执行 `git revert <本轮提交 SHA>`，保留历史。
- `progress.md`：追加本轮实施与验证记录。
- `.github/workflows/build-android-personal.yml`：显式启用个人 Gradle 构建与个人资料生成。
- `apps/android/README.md`：标明个人正式包、手动验包、许可内容门禁和设备偏好。
- `apps/android/app/build.gradle`：按参数隔离应用 ID、品牌资源、权限及离线政策。
- `apps/android/app/src/main/AndroidManifest.xml`：从共用清单移出个人 OTA 权限和提供器。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`：仅为个人版显示更新入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/CrossDeskApplication.java`：仅个人版清理更新缓存并初始化更新管理器。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：登记设备隐私屏自动开启标签。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：接入设备隐私屏偏好；仅个人版显示更新提示并执行撤权清理。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：撤掉广播推断写回；用有效会话与已报告桌面阶段判断恢复。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateApkProvider.java`：集中构造 OTA 缓存 URI 及子路径。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateInstaller.java`：标识个人版，主动撤销缓存 URI 读权限。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManager.java`：在下载队列内撤销临时授权并删除缓存，防止尾部回调覆盖撤权状态。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：仅推导自动开启；未知 Windows 阶段立即失效，已知非 Windows 保留首帧回退。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RecentConnections.java`：管理设备隐私屏键的显式设置和清除。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemotePrivacyScreen.java`：没有已确认可交互阶段时不消费等待中的 Windows 命令。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-de/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-es/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-fr/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-iw/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-ja/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-ko/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-pt/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-ru/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values-tr/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/main/res/values/strings.xml`：同步本语言的设备隐私屏文案。
- `apps/android/app/src/official/res/values/app_branding.xml`：恢复官方默认名称。
- `apps/android/app/src/personal/AndroidManifest.xml`：仅个人构建添加私有 OTA 权限和提供器。
- `apps/android/app/src/main/res/values-b+zh+Hans/app_branding.xml` → `apps/android/app/src/personal/res/values-b+zh+Hans/app_branding.xml`：将原个人版名称移至个人资源。
- `apps/android/app/src/main/res/values-b+zh+Hant/app_branding.xml` → `apps/android/app/src/personal/res/values-b+zh+Hant/app_branding.xml`：将原个人版名称移至个人资源。
- `apps/android/app/src/main/res/values/app_branding.xml` → `apps/android/app/src/personal/res/values/app_branding.xml`：将原个人版名称移至个人资源。
- `apps/android/scripts/generate_notices.py`：默认复制根隐私政策原始字节，个人模式显式选择个人隐私政策与来源。
- `apps/android/test/android/java/cn/crossdesk/mobile/PersonalUpdateInstrumentedTest.java`：只在个人安装包检查 OTA 文件提供器。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`：用环回 TLS 与可控队列验证待安装撤权和下载提交竞态。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：回归匿名广播、空或未知 Windows 阶段、设备设置和隔离。
- `apps/android/隐私政策.md`：同步中英文设备偏好和撤回授权说明。
- `docs/安卓自用版构建与交付.md`：区分发布推送与手工登记；补充签名、隐私屏及 OTA 真机验收。
- `localization/catalog.json`：新增设备隐私屏显式设置的 Android 翻译。

## 2026-12-11 - Task: Android b12 自动 ID 直连失败后单次中继回退

### What was done

- 自动 ID 会话只有在已确认直连、主机准入和 DTLS 安全数据通道后，遇到传输失败或断开终态才以新会话走一次仅中继重连。旧会话先退出，回退连接重新进行 ID 登录及 ICE 签发；认证拒绝、主动断开、曾走过中继及不允许回退的模式保持原行为。
- 前台、画中画和后台保活展示重连提示；关闭或取消会终止当前连接周期。日志记录选路类型、失败状态、持续时长和新中继的本地 TURN 协议，不打印设备标识或凭据。个人版构建号按既有 Gradle 属性升至 12。

### Testing

- Android SDK 36.1 + JDK 17 + AAPT2，分别生成两版实际资源 ID，编译 53 个应用源码及 3 个 JVM 测试源码文件；官方版和个人版各 26 项 JUnit 全部通过（含 8 项回退决策和原隐私屏测试）；两版各 11 个仪器测试源码文件编译通过，未在设备运行。校验了两版包名及 `versionCode=12`。
- NDK `28.2.13676358` 针对 ARM64/API 26 对 `rtc_bridge.cpp` 运行语法检查并编译对象文件，核对 `nConnect` 的 Java/JNI 签名。安卓资源 26 个 XML、两份工作流 YAML、个人版 10 个 Bash 步骤及 12 语言生成检查通过；`git diff --check` 通过。
- 保持 MiniRTC 指针 `132bc270244a96f9a51319abf1291887a0290aa6` 与子模块干净。未执行完整 APK 链接签名和 Android/Windows 实机复测；Linux 构建脚本测试依赖 `fcntl`，Windows 未运行该项。

### Notes

- 回滚基线 `4dc5b9621c89c4057d30bc54bde827b45014fe11`；回退本轮执行 `git revert <本轮提交 SHA>`，保留历史。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RelayFallbackPolicy.java`：判定已认证直连失败及是否可消费一次切换机会。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：按路径、安全通道和主机准入做单次回退；在旧连接销毁后创建新连接。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：清除旧输入及远桌界面状态，展示重连提示和取消入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`：服务持有期间替换当前会话和本次收到的主机状态。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：重连期间更新现有保活通知，保留断开操作。
- `apps/android/native/rtc_bridge.cpp`：将新会话限定为 `ForceUdpTcp`，上报实际路径的脱敏 TURN 协议。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RelayFallbackPolicyTest.java`：覆盖一次回退、重复失败、未认证、取消、中继、IP 直连和手动重开的边界。
- `apps/android/gradle.properties`：构建号从 11 递增到 12。
- `localization/catalog.json`：新增 12 语言的 Android 回退提示。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：登记回退提示的 Android 资源键。
- `apps/android/app/src/main/res/values/strings.xml`：生成英语回退提示。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：生成简体中文回退提示。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：生成繁体中文回退提示。
- `apps/android/app/src/main/res/values-de/strings.xml`：生成德语回退提示。
- `apps/android/app/src/main/res/values-es/strings.xml`：生成西班牙语回退提示。
- `apps/android/app/src/main/res/values-fr/strings.xml`：生成法语回退提示。
- `apps/android/app/src/main/res/values-iw/strings.xml`：生成希伯来语回退提示。
- `apps/android/app/src/main/res/values-ja/strings.xml`：生成日语回退提示。
- `apps/android/app/src/main/res/values-ko/strings.xml`：生成韩语回退提示。
- `apps/android/app/src/main/res/values-pt/strings.xml`：生成巴西葡萄牙语回退提示。
- `apps/android/app/src/main/res/values-ru/strings.xml`：生成俄语回退提示。
- `apps/android/app/src/main/res/values-tr/strings.xml`：生成土耳其语回退提示。
- `docs/安卓自动中继回退.md`：说明回退条件、提示、诊断和真机验收方法。
- `progress.md`：追加本轮实施和验证记录。

## 2026-12-11 - Task: Android b12 第 1 轮终审修补（A-01、A-02、B-01）

### What was done

- A-01：本机身份信令失败只中止仍在等待本机 ID 的初连。已提交本机 ID 的控制连接和回退连接由各自的信令报告失败，身份 peer 回调不会打断它们。
- A-02：明确 Android 本地配置与 MiniRTC TURN 模式的对应关系。`132bc270` 的普通公开回调不提供成功签发的 ICE 端点；原始信令适配器会接管登录和重连凭据。保留原认证流程，仅 STUN 或无可用 TURN 时由 MiniRTC 拒绝单次 `ForceUdpTcp` 申请并结束。
- B-01：后台保活通知收起时显示 12 语言短摘要，展开查看完整重连提示；常规保活提示和返回、断开操作保持原样。

### Testing

- 分别链接官方与个人配置的 AAPT2 资源，验证包名及 b12 版本（`cn.crossdesk.mobile` / `1.7.9`、`io.github.asphyxiachoke.crossdesk.personal` / `1.7.9-1`）；两版实际资源均含 12 套短文与全文，短文 7–28 字符（德 17、西 19、葡 28、中 7、英 19）。
- Android SDK 36.1 / JDK 17，各配置均以 `android.jar` 在 JSON 依赖前编译 54 个应用源码和 5 个 JVM 测试源码；分别运行全部 32 项 JUnit，0 失败，含隐私屏、信令隔离、模式映射与通知回归。抽取实际 Activity/NativeSession 回调的 JVM 用例在原提交复现了身份故障误终止回退，在修补后通过，并确认等待身份时正常结束、回退控制信令失败仍正常结束。
- NDK `28.2.13676358` 对 `rtc_bridge.cpp` 完成 ARM64/API 26 语法检查和对象编译；两版 `javap` 分别匹配 33 个 JNI 方法及 4 个回调签名。`localization/generate.py --check`、26 个 XML、2 份工作流 YAML、18 个 Bash 与 2 个 Python 脚本片段语法检查、`git diff --check` 均通过。
- 两版各 12 个 Android 仪器测试源码编译通过；设备上的通知展示、实际网络回退和正式 APK 构建签名尚未验收。

### Notes

- 回滚：在当前分支可执行 `git revert HEAD`（以本轮提交为 HEAD 时）；本轮唯一父提交为 `432f3bc5075215cfc9b965c6057964a34273c1bb`。MiniRTC gitlink 维持 `132bc270244a96f9a51319abf1291887a0290aa6`；版本号及签名配置未改。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：按当前会话的身份依赖处理身份回调。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：记录身份依赖与移交，保持回退控制 peer 的失败独立，并注明 TURN 签发可见范围。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionSignaling.java`：区分身份 peer、等待本机身份和独立控制 peer，分派相应失败回调。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RelayFallbackPolicy.java`：归集本地代理和会话类型对应的 TURN 模式。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：保活通知设置短摘要及展开全文。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/L10n.java`：共享前台与后台的完整重连文案。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：生成新增 Android 短摘要的资源映射。
- `localization/catalog.json`：登记仅 Android 使用的 12 语言短摘要。
- `apps/android/app/src/main/res/values/strings.xml`：生成英语短摘要。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：生成简体中文短摘要。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：生成繁体中文短摘要。
- `apps/android/app/src/main/res/values-de/strings.xml`：生成德语短摘要。
- `apps/android/app/src/main/res/values-es/strings.xml`：生成西班牙语短摘要。
- `apps/android/app/src/main/res/values-fr/strings.xml`：生成法语短摘要。
- `apps/android/app/src/main/res/values-iw/strings.xml`：生成希伯来语短摘要。
- `apps/android/app/src/main/res/values-ja/strings.xml`：生成日语短摘要。
- `apps/android/app/src/main/res/values-ko/strings.xml`：生成韩语短摘要。
- `apps/android/app/src/main/res/values-pt/strings.xml`：生成巴西葡萄牙语短摘要。
- `apps/android/app/src/main/res/values-ru/strings.xml`：生成俄语短摘要。
- `apps/android/app/src/main/res/values-tr/strings.xml`：生成土耳其语短摘要。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RelayFallbackPolicyTest.java`：校验代理与回退模式的本地映射。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionSignalingTest.java`：校验身份故障与控制故障的处理范围。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RemoteSessionNotificationTest.java`：校验重连通知的文案选择及普通状态不变。
- `apps/android/test/android/java/cn/crossdesk/mobile/RelayNotificationTest.java`：校验实际 Android 通知携带短摘要与展开全文。
- `docs/安卓自动中继回退.md`：说明身份信令范围、平台通知和只能在单次尝试中确认的 TURN 可用性。
- `progress.md`：追加修补、验证和回滚记录。

## 2026-12-14 - Task: Android 自用纯净版同步官方 1.7.10 主线并准备 b13

### What was done

- 在本地实施分支以 CrossDesk `958e0f273bdc0348d3c6fac6ed4d808fa7eaad22` 和 MiniRTC `92ba94642bfd5f640b30fc814d5ffce89a392032` 为基线重放个人定制，保留新版文件、输入、解锁、主题、视频和 ICE 路径缓存。
- 官方及个人版按包名区分品牌、安装能力和离线政策；个人版继续通过自建 HTTPS 检查更新。设备设置单独保存隐私选择，Windows 首次自动保护须等主机明确报告用户桌面。
- 安全直连断流仅可回退一次；手动强制中继、全量代理、曾经走过中继和未准入会话均排除。身份信令与控制会话独立；通知提供短摘要和展开详情。
- 个人工作流以 `1.7.10` / `13` / `PATCH_NUMBER=0` 命名，缓存按 MiniRTC 提交及共用输入区分，保持原签名门禁。未执行推送、发布或真机安装。

### Testing

- 在仓外 `D:\CrossDesk-stage2-verify\sync1710-android-stage2b` 执行 `python -X utf8 -B <隔离目录>\steps.py` 和 `python -X utf8 -B <隔离目录>\check.py preflight`。前七步 Git 快照双配置依次各通过 8、8、16、18、19、27、38 项 JVM 测试。
- b13 双配置 AAPT2 36.0.0 编译、链接，SDK 36.1 优先编译各 59 份应用源码、5 份 JVM 和 12 份设备测试源码；JUnit 各 40/40 通过，D8、权限和离线资料校验通过。全局 1360 个词条、Android 每语言 520 个键，12 种语言一致，无缺失和重复。
- NDK 28.2.13676358 编译 API 26 AArch64 JNI 对象，36 个方法声明、签名和导出匹配，验证网络回调与缓存接口。原生协议、视频管线、24 组网络报告通过；离线编译固定版本的两段真实协商函数，8 组通过，强制仅中继且无可用 TURN 时未创建连接或提交 ICE 工作。
- 发布器 16 项离线测试及 b12 存档双重验签通过，12→13 放行、12→9、12→12、13→13 拒绝。两个 YAML、个人工作流 10 段 shell 语法、版本脚本、本地化生成器及基线差异空白检查通过。Windows 用占位模块仅隔离未调用的 fcntl 文件锁，Xmake 选择测试 4 项通过。
- 提交后按同一套命令在干净 HEAD 复跑，最终 SHA 和实测记录见仓外交付《阶段2B-Android实施报告》。完整 Gradle 与原生链接、正式签名、覆盖安装和 Android/Windows 联动留待 CI 与真机。

### Notes

- 源码回滚点：在干净工作树执行 `git switch --no-recurse-submodules AsphyxiaChoke/sync-v179-android-impl`，再执行 `git -C deps/submodules/minirtc switch --detach --no-recurse-submodules 132bc270244a96f9a51319abf1291887a0290aa6`，核对主仓为 `66a6ba930f3d5992bd8c033b9d77393846a6d830`。已安装 b13 的设备须用同包名、同证书且序号大于 13 的修复包前向恢复。
- `.github/workflows/build-android-personal.yml`：恢复个人专线构建、验包和固定证书签名，更新补丁号及原生缓存键。
- `.github/workflows/build.yml`：通用构建排除 Android 专线。
- `apps/android/README.md`：更新双配置构建、签名和 b13 正式制品复验命令。
- `apps/android/app/build.gradle`：选择包名、品牌资源、个人清单、政策及 JVM 依赖。
- `apps/android/app/src/main/AndroidManifest.xml`：共用主清单通过品牌资源显示名称。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`：接入个人软件更新、诊断和离线资料页面。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementInbox.java`：移除公告收件箱及状态缓存。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementText.java`：移除公告文案解析。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementView.java`：移除公告列表和详情视图。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateChecker.java`：移除官方升级查询。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`：重绑后台控制会话并在重连时重置旧状态。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/CrossDeskApplication.java`：仅个人版启动时清理旧更新缓存。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/L10n.java`：复用中继重连长文案。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：根据当前 Android 词条生成资源映射。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：整合主题、个人更新、隐私偏好及重连和前后台生命周期。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MobileUi.java`：提供更新红点并移除公告专用图标，保留文件刷新图标。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：接入桌面阶段、独立解锁、身份信令和安全直连回退。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateApkProvider.java`：按私有内容 URI 只读提供已验证安装包。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateClient.java`：限制 HTTPS 同源下载并校验长度和 SHA-256。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateInstaller.java`：预检包名、安装序号和签名者，衔接系统安装授权。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManager.java`：管理静默检查、下载和撤销授权后的队列清理。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManifest.java`：严格解析 Android 通道并按安装序号比较。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：按当前会话桌面与隐私状态判断首次自动开启资格。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RecentConnections.java`：按服务器及设备保存未设、开、关三态偏好。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RelayFallbackPolicy.java`：仅对已安全准入且未走过中继的自动直连允许单次回退。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemotePrivacyScreen.java`：限制待确认隐私操作的确认时机。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：中继重连通知使用短摘要和可展开全文。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVersionCheck.java`：移除远端版本升级提醒。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`：在新版控制菜单中按当前状态显式请求隐私开关。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionSignaling.java`：区分身份连接、等待身份和独立控制连接。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：生成简体中文的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：生成繁体中文的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-de/strings.xml`：生成德语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-es/strings.xml`：生成西班牙语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-fr/strings.xml`：生成法语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-iw/strings.xml`：生成希伯来语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-ja/strings.xml`：生成日语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-ko/strings.xml`：生成韩语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-pt/strings.xml`：生成巴西葡萄牙语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-ru/strings.xml`：生成俄语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values-tr/strings.xml`：生成土耳其语的更新、隐私及通知资源。
- `apps/android/app/src/main/res/values/strings.xml`：生成英语的更新、隐私及通知资源。
- `apps/android/app/src/official/res/values/app_branding.xml`：提供官方版英语应用名称。
- `apps/android/app/src/personal/AndroidManifest.xml`：仅为个人版声明安装权限和私有 Provider。
- `apps/android/app/src/personal/res/values-b+zh+Hans/app_branding.xml`：提供个人版简体中文应用名称。
- `apps/android/app/src/personal/res/values-b+zh+Hant/app_branding.xml`：提供个人版繁体中文应用名称。
- `apps/android/app/src/personal/res/values/app_branding.xml`：提供个人版英语应用名称。
- `apps/android/gradle.properties`：设置 Android 1.7.10 安装序号 13。
- `apps/android/licenses/OPEN_SOURCE_NOTICE.txt`：记录自用版本和对应源码、许可说明。
- `apps/android/native/rtc_bridge.cpp`：移除公告事件、缓存和官方升级 JNI，保留新版共用接口。
- `apps/android/scripts/generate_notices.py`：按配置生成离线政策、源码修订和许可资料。
- `apps/android/test/android/java/cn/crossdesk/mobile/AnnouncementInboxTest.java`：移除已删除公告功能的设备测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/AppUpdateCheckerTest.java`：移除官方升级检查设备测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/PersonalUpdateInstrumentedTest.java`：覆盖个人包名、安装预检及私有 URI。
- `apps/android/test/android/java/cn/crossdesk/mobile/PrivacyConsentTest.java`：适配个人版授权与撤销流程。
- `apps/android/test/android/java/cn/crossdesk/mobile/RelayNotificationTest.java`：检查 Android 通知的收起和展开内容。
- `apps/android/test/android/java/cn/crossdesk/mobile/RemoteVersionCheckTest.java`：移除旧远端版本弹窗测试。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`：验证 OTA 解析、b12 到 b13 顺序、环回 TLS 和撤权窗口。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：验证设备隔离、解锁回执、阶段乱序及多控制端行为。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RelayFallbackPolicyTest.java`：覆盖入会参数、代理、粘性中继及终态限制。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RemoteSessionNotificationTest.java`：核对 12 种语言的短摘要及长文案。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionSignalingTest.java`：覆盖身份断线恢复、重复 ID 及回退控制链独立失败。
- `apps/android/test/verify_apk.py`：核对个人包名、Provider、DEX 地址、许可和源码元数据。
- `apps/android/隐私政策.md`：说明自建更新、锁屏解锁、文件、剪贴板及 ICE 路径缓存。
- `docs/安卓自动中继回退.md`：说明回退资格、无 TURN 时的真实拒绝时点和验收方法。
- `docs/安卓自用版构建与交付.md`：记录 b13 版本、工作流、签包和覆盖安装门禁。
- `localization/catalog.json`：合并个人更新、隐私、通知词条，保留文件浏览器共用文案。
- `progress.md`：承接 b12 历史并追加本轮实施、验证和回滚记录。
- `阶段2B-Android实施报告.md`（指定仓外交付目录）：记录最终提交、复跑命令、证据和验收边界。

## 2026-12-14 - Task: Android 1.7.10 b13 第 1 轮终审修补与复验

### What was done

- 收紧自动隐私屏的发送条件，隔离旧会话及旧屏幕的弹窗、文件结果与超时，覆盖 A-M01 至 A-M03。
- 收紧折叠通知字宽并保留展开原因，修正德语网络状态、清除三条旧提示，覆盖 B-01 至 B-03。
- 补全个人构建的共享编译输入、缓存摘要和 Android 专线推送隔离，覆盖 B-04、B-05。

### Testing

- 在 `D:\CrossDesk-stage2-verify\sync1710-android-r1-fix` 隔离执行。原版两配置均复现两次失效开启、跨屏旧选择、误关后台连接，7 种语言在 26dp 超宽。修补提交 `8060a18019f52e12adbfb9acf687d2602ec265e2` 用 `python -X utf8 -B D:\CrossDesk-stage2-verify\sync1710-android-r1-fix\check.py verify` 整套通过，最终提交同命令参数换为 `final`，证据见 `final/check.log` 与仓外报告。
- 双配置各通过清单合并、AAPT2、SDK 36.1 优先 javac、47 项 JVM、12 个设备测试类编译和生产 D8。两版各 35 个探针会话创建与销毁配平；锁屏和主机解除的旧开启均为 0，正常开启、手动关和锁定各 1；旧面板调用 0，旧文件结果与超时不影响新连接，原会话 5 分钟超时仍结束 1 次。
- 12 种语言各 517 键，22/26dp 字号最大宽度分别 163.8/193.5dp，生产 DEX 与资源旧片段及资源 ID 命中 0。15 份 YAML、107 段 Bash、18 个单文件触发与摘要变更通过；普通 Android 专线推送仅匹配个人构建。
- ARM64 JNI 36 项签名、MSVC 协议与视频管线、8 组 ICE、24 组网络报告、客户端版本、资源生成器、发布器 16 项离线测试、b12 验签及 12→13 放行、对官方基线的 `git diff --check` 均通过。正式 CI 签包和真机验收待执行。

### Notes

- 回滚点：`509fabd050a3cf83262b6c7578055ef5c8ebe904`。需要复现修补前版本时，在干净工作树执行 `git switch --detach 509fabd050a3cf83262b6c7578055ef5c8ebe904`，返回执行 `git switch AsphyxiaChoke/sync-v1710-android-impl`。固定 MiniRTC 与本地 b12 锚点保留。
- `.github/workflows/build-android-personal.yml`：四组桌面共享输入同时加入构建触发和原生缓存摘要。
- `.github/workflows/build-cli.yml`：CLI 的分支推送排除 Android 专线。
- `.github/workflows/build-mcp.yml`：MCP 的分支推送排除 Android 专线。
- `.github/workflows/check-versions.yml`：独立版本检查排除 Android 专线并明确保留全部标签。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：生成 517 项 Android 资源映射，移除三个旧提示键。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：前后台切换时清理旧面板，按会话、控件、屏幕和文件请求归属复核迟到操作。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：按 RTC 最新报告代次复核自动开启并与手动隐私操作分离。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：使排队恢复请求只能被发送或撤销一次，过期回调只能清理自己的等待状态。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemotePrivacyScreen.java`：主线程与发送队列共用 5 秒新鲜度上限。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`：会话结束关闭完整菜单，分辨率选择携带原始目标并拒绝失效对话框。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionTarget.java`：按实例判断会话与保活归属，校验面板的控件和显示器身份。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：重新生成简体中文资源，去掉三条旧提示。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：重新生成繁体中文资源，去掉三条旧提示。
- `apps/android/app/src/main/res/values-de/strings.xml`：重新生成德语资源，去掉三条旧提示，同步短摘要和 SRTP 开启文案。
- `apps/android/app/src/main/res/values-es/strings.xml`：重新生成西班牙语资源，去掉三条旧提示，同步短摘要。
- `apps/android/app/src/main/res/values-fr/strings.xml`：重新生成法语资源，去掉三条旧提示，同步短摘要。
- `apps/android/app/src/main/res/values-iw/strings.xml`：重新生成希伯来语资源，去掉三条旧提示，同步短摘要。
- `apps/android/app/src/main/res/values-ja/strings.xml`：重新生成日语资源，去掉三条旧提示。
- `apps/android/app/src/main/res/values-ko/strings.xml`：重新生成韩语资源，去掉三条旧提示。
- `apps/android/app/src/main/res/values-pt/strings.xml`：重新生成葡萄牙语资源，去掉三条旧提示，同步短摘要。
- `apps/android/app/src/main/res/values-ru/strings.xml`：重新生成俄语资源，去掉三条旧提示，同步短摘要。
- `apps/android/app/src/main/res/values-tr/strings.xml`：重新生成土耳其语资源，去掉三条旧提示，同步短摘要。
- `apps/android/app/src/main/res/values/strings.xml`：重新生成英语资源，去掉三条旧提示，同步短摘要。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：验证锁屏、本机解除、已开启、不支持、过期、重新取得证据与手动操作隔离。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RemoteSessionNotificationTest.java`：对 12 种实际摘要校验 22/26dp 字号下的 212dp 字宽限制。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionTargetTest.java`：验证回退、控件重建、显示器变化及保活连接与文件选择不一致时拒绝旧操作。
- `apps/harmony/entry/src/main/ets/mobile/LocalizationData.ets`：随共用目录生成 Harmony 德语 SRTP 开启文案。
- `apps/ios/CrossDeskMobile/Resources/de.lproj/Localizable.strings`：随共用目录生成 iOS 德语 SRTP 开启文案。
- `docs/安卓自动中继回退.md`：说明隐私恢复、旧面板和文件选择的有效范围与真机验收。
- `docs/安卓自用版构建与交付.md`：补充专线触发和共享原生依赖缓存维护规则。
- `localization/catalog.json`：缩短中继通知、修正德语 SRTP 开启文案，移除三个仅 Android 的孤立引用。
- `progress.md`：追加本轮修补、隔离验证与回滚记录。
- `阶段2B-第1轮终审修补报告.md`（指定仓外交付目录）：记录最终干净提交、两路原反例、复验数据与交付边界。

## 2026-12-14 - Task: Android b13 第 2 轮 A-M01 收件时点与自动隐私屏复验

### What was done

- 在 Java 控制回调入口记录到达时刻，主机准入、服务阶段和隐私状态在排入 RTC 前登记。自动开启只认主线程已应用的依据，发送认领与新报告登记互斥，调用 JNI 前释放收件锁。
- 隐私状态的 5 秒有效期包含排队等待；主机本地解除后本会话不再自动开启。手动操作保持独立。

### Testing

- 隔离目录 `D:\CrossDesk-stage2-verify\sync1710-android-r2-fix`。修补前两版“开启 → 报告”的锁屏和本机解除均误发 5/5，超过 5 秒均误发 1 次。`python -X utf8 -B D:\CrossDesk-stage2-verify\sync1710-android-r2-fix\check.py verify` 通过；干净提交复验使用参数 `final`，证据见 `final/check.log` 和仓外报告。
- 修补后两版的两种入队顺序、两种失效均为 0/5，超龄开启为 0，补新鲜状态后仅 1 次。手动关闭、锁定各 1 次。每版 1,000 条并发投递有序、1,000 次认领与取消竞争单赢家；阻塞 JNI 期间仍可收件。弹窗 26/26、文件选择 12/12 通过。
- 两版清单合并、AAPT2、SDK 36.1 javac、生产 D8、各 53 项 JVM 与 12 个设备测试类编译通过。ARM64 JNI 36 项、客户端版本、本地化生成器和对官方基线的差异检查通过。设备测试未上机执行。

### Notes

- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：在回调入口传递原始时间和报告代次，认领后在锁外调用 JNI。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：按会话串行登记、投递与认领，只有采纳的隐私状态能更新有效期。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：新增 6 项排队失效、代次、新鲜度和无关流量回归。
- `docs/安卓自动中继回退.md`：说明已收未处理的报告与 5 秒有效期的起点。
- `progress.md`：追加本轮实施、验证与回滚记录。
- `阶段2B-第2轮AM01修补报告.md`（指定仓外目录）：记录最终提交和隔离复验结果。
- 回滚点：`91190db80109eefbf03cafd2f9afa217b69adbe7`。可在干净工作树执行 `git switch --detach 91190db80109eefbf03cafd2f9afa217b69adbe7`，返回执行 `git switch AsphyxiaChoke/sync-v1710-android-impl`。
- 2026-12-14 Android b13 CI 修补：`RemoteSessionNotificationTest.java` 改用固定字宽表，`progress.md` 追加本行；Testing：限制为 `java.base,java.xml,java.logging` 后双版生产与单测编译通过，各 54/54，12 语种通过、旧葡俄英超宽均检出，展开样式字节码通过；回滚点 `2a10fbc0fcf8b8eb1c24895c5941a4c6cda7aff4`。

## 2026-12-16 - Task: Android 1.7.12 b14 同步官方主线并复核个人安装线

### What was done

- 从官方 `68814399692f908403ce3d1a9ada880f809a56c4` 重放个人功能，MiniRTC 沿用官方 `ff248d3724b86b2ad19f49ec7395c6be112b126e`。保留新光标、虚拟鼠标、方向、游戏布局和可选双向剪贴板，合入双配置、纯净入口与个人更新。
- 保留按设备隐私三态、5 秒含排队的回调收件与原子认领、安全直连单次回退、后台及窗口归属。更新中英政策、通知、共享输入覆盖和 b13 → b14 验收。

### Testing

- 前六批功能树：SDK 36.1、AAPT2 和 Manifest Merger 32.1.0 双配置通过；限制 `java.base,java.xml,java.logging` 编译，62 个生产源、6 组 JVM 各 55/55、各 12 个设备测试类编译。D8 API 26、政策与资料、纯净 DEX、12 × 525 键、3 个孤立片段零命中。设备测试未上机。
- 双配置同源探针：锁屏/本机解除两种入队次序各 0/5；超龄 0；隐私失效 12 例、1000 次收件及 1000 次认领竞争通过；弹窗 26 例、选择器 12 例和剪贴板、方向、包名交叉验证通过。
- NDK r28c 强制包含生成头的 ARM64 API 26 桥接对象 36/36 与 JNI_OnLoad 通过。MSVC x64 协议、视频及 MiniRTC 两路径各 10 组通过，无允许 TURN 时强制中继不创建 ICE。
- 版本、本地化、15 份工作流、106 段 Bash、65/65 输入摘要、专线唯一触发、离线发布器 16/16 及 13 → 14 放行、13 → 13/12 拒绝通过。最终提交的完整复验见指定仓外报告；未进行完整 Linux 原生链接、正式签名、真机和线上验收。

### Notes

- 代码回滚点：`b3a70f469372bdaa3240a06aeca3226e3f6ebc20`。干净工作树执行 `git switch --recurse-submodules AsphyxiaChoke/sync-v1710-android-impl`，恢复本轮用 `git switch --recurse-submodules AsphyxiaChoke/sync-v1712-android-impl`。已安装的客户端续版需更高安装序号。
- 仓外 `阶段2B-Android实施报告.md`：记录最终提交、复验证据与设备验收边界。
- 以下为相对官方主线的 76 个文件，含方案要求由 `RemoteOrientation` 自行清理方向键的额外路径：

- `.github/workflows/build-android-personal.yml`：恢复个人验包和独立签名，绑定 MiniRTC gitlink，补齐两条间接头的触发和摘要。
- `.github/workflows/build-cli.yml`：排除 Android 专线普通推送，沿用上游 cli-pack 文件名传递。
- `.github/workflows/build-mcp.yml`：排除 Android 专线普通推送，保留 MCP 标签语义。
- `.github/workflows/build.yml`：排除 Android 专线普通推送，保留上游版本校验与标签构建。
- `.github/workflows/check-versions.yml`：排除专线普通推送，保留全部标签和其他分支。
- `apps/android/README.md`：更新 b14 验包、剪贴板和文件选择流程。
- `apps/android/app/build.gradle`：恢复双包名、品牌资源和个人构建资料生成。
- `apps/android/app/src/main/AndroidManifest.xml`：双配置共用品牌资源入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`：恢复自建更新入口及离线资料。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementInbox.java`：移除公告收件与缓存。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementText.java`：移除公告文本解析。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementView.java`：移除公告视图。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateChecker.java`：移除官方升级检查。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`：恢复后台替换归属，保留三参光标回调。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/CrossDeskApplication.java`：仅在个人版启动清理更新缓存。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/L10n.java`：提供完整回退原因。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：由词典生成 Android 键映射。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：整合授权、设备偏好、回退与弹窗归属，保留剪贴板焦点和方向设置。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MobileUi.java`：按包显示品牌，保留新交互图标。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：整合隐私收件和原子认领、独立身份、单次中继与首帧显示器。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateApkProvider.java`：按 URI 向系统安装器提供已核验的缓存包。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateClient.java`：恢复 HTTPS 同源下载、长度与摘要核验。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateInstaller.java`：校验包名、安装序号和签名后请求系统安装。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManager.java`：恢复检查、下载、取消复用和撤权清理。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManifest.java`：恢复清单解析与安装序号比较。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：恢复报告到达计时、桌面阶段门槛及单次自动开启。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RecentConnections.java`：按服务器和设备分别存储三态隐私偏好。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RelayFallbackPolicy.java`：仅安全准入的纯直连终态可消费一次回退机会。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteOrientation.java`：在类内清理方向两键，保留设备隐私设置。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemotePrivacyScreen.java`：按报告新鲜度及交互状态确认隐私请求。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：恢复短通知及展开详情。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVersionCheck.java`：移除远端升级查询。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`：整合第 9 号隐私按钮和显示器归属，沿用 19 项菜单。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionSignaling.java`：隔离身份与控制连接的状态。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionTarget.java`：校验会话、面板与显示器标识。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-de/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-es/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-fr/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-iw/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-ja/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-ko/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-pt/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-ru/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values-tr/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/main/res/values/strings.xml`：由词典生成该语种的 525 个 Android 键。
- `apps/android/app/src/official/res/values/app_branding.xml`：保留默认包品牌资源。
- `apps/android/app/src/personal/AndroidManifest.xml`：仅个人版声明安装权限与私有 Provider。
- `apps/android/app/src/personal/res/values-b+zh+Hans/app_branding.xml`：恢复个人版品牌资源。
- `apps/android/app/src/personal/res/values-b+zh+Hant/app_branding.xml`：恢复个人版品牌资源。
- `apps/android/app/src/personal/res/values/app_branding.xml`：恢复个人版品牌资源。
- `apps/android/gradle.properties`：设为 1.7.12 / 14。
- `apps/android/licenses/OPEN_SOURCE_NOTICE.txt`：说明自用分支与源码来源。
- `apps/android/native/rtc_bridge.cpp`：删除公告与官方升级 JNI 入口，沿用上游剪贴板和光标参数。
- `apps/android/scripts/generate_notices.py`：按配置生成政策、源码版本和离线资料。
- `apps/android/test/android/java/cn/crossdesk/mobile/AnnouncementInboxTest.java`：随公告收件入口移除旧测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/AppUpdateCheckerTest.java`：随官方升级入口移除旧测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/PersonalUpdateInstrumentedTest.java`：恢复安装权限、Provider 和更新缓存设备测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/PrivacyConsentTest.java`：适配纯净版授权场景。
- `apps/android/test/android/java/cn/crossdesk/mobile/RelayNotificationTest.java`：覆盖折叠摘要与展开详情。
- `apps/android/test/android/java/cn/crossdesk/mobile/RemoteVersionCheckTest.java`：随远端升级入口移除旧测试。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`：恢复清单和本地 HTTPS 测试，新增 b13 升 b14、同号及逆序断言。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：恢复真实消息、时效与认领回归。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RelayFallbackPolicyTest.java`：覆盖路径、安全准入、代理和强制中继组合。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RemoteSessionNotificationTest.java`：沿用 b13 固定前进宽度表，读取实际 XML，验证超宽反例。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionSignalingTest.java`：验证身份断开、重复 ID 和控制连接边界。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionTargetTest.java`：验证替换、控件和屏幕归属。
- `apps/android/test/verify_apk.py`：恢复个人验包、来源、权限、DEX 与离线资料检查。
- `apps/android/隐私政策.md`：中英说明本次会话双向剪贴板、后台行为、自建更新和撤权。
- `apps/harmony/entry/src/main/ets/mobile/LocalizationData.ets`：同步词典派生的德语 SRTP 文本。
- `apps/ios/CrossDeskMobile/Resources/de.lproj/Localizable.strings`：同步词典派生的德语 SRTP 文本。
- `docs/安卓自动中继回退.md`：对齐 ff248d3724b8、回退与自动开启边界。
- `docs/安卓自用版构建与交付.md`：更新 b14 交付、缓存覆盖与设备验收。
- `localization/catalog.json`：合并自用词条、德语修正和 Android 孤立项清理。
- `progress.md`：保留 b13 全部记录并追加本轮验证及回滚点。

## 2026-12-16 - Task: Android 1.7.12 b14 第 1 轮剪贴板同步修补（A38-M01、A38-M02）

### What was done

- 换屏或首份显示信息使弹窗归属失效时，立即关闭旧窗口并重算焦点；被拒绝的开关操作恢复实际值，新窗口继续支持开关和四项手动操作。
- 自动收发仅在同一段连续授权和有效焦点内生效。关闭、失焦、暂停、进入画中画后丢弃旧排队发送；未获授权或已过期的入站文本只供手动操作。保留重新聚焦时补发新复制文本的行为。

### Testing

- 在 `D:\CrossDesk-stage2-verify\sync1712-android-r1-fix` 双配置复现旧版两项反例。修补后以 SDK 36.1、`javac --limit-modules java.base,java.xml,java.logging` 各编译 62 份生产源码、7 份单测和 12 份设备测试，JVM 各 59/59 通过。
- 两版 EdgeProbe 中 B→B 保持、B→C 和空标识→A 关闭旧窗；有效窗口关闭开关后 JNI 增量均为 0，本机内容未被覆盖。QueueProbe 四种边界各 +0，未开启时入站保留 `local`；直接和保活会话恢复后旧任务不回放，手动发送、前台补发和新入站回写通过。
- SurfaceProbe 失效开启合计 0/40，AgingProbe 超过 5 秒开启 0 次，PrivacyProbe、InboxProbe、UiProbe 均通过。版本、本地化及官方基线差异空白检查通过。以上为离线 JVM 与 JNI 计数替身验证，设备测试仅编译。

### Notes

- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：清理失效弹窗和焦点，保留远端文本供手动复制。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/ClipboardSync.java`：按连接发布和撤销每段自动同步的有效授权。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：区分手动和自动发送，在入站回调和实际执行点核对授权。
- `apps/android/test/unit/java/cn/crossdesk/mobile/ClipboardSyncTest.java`：覆盖显示标识更新、重新授权和跨线程排队失效。
- `progress.md`：追加本轮修补、验证与回滚依据。
- 回滚点：`205c3399a3e0c12b703cb01d89a2c41b47355640`；本轮为单个本地提交，可在该提交为分支顶端且工作区干净时执行 `git revert --no-edit HEAD`。

## 2026-12-18 - Task: 阶段 2B Android 同步官方 1.7.13-1 b15 与 #1140（Item 43）

### What was done

- 从正式标签 `v1.7.13-1-20261218`（`e10806879d98e4dab6cf82ce910d45b57b2c1ab5`）建立独立施工分支，沿用 MiniRTC `ba4208abda6dd286676116e4a03407be6508195f`。恢复双配置、纯净入口、自建更新和个人默认信令，保留已存服务器与各自的凭据及设备偏好。
- 衔接官方画质、帧率、锁屏操作与键位映射。保留隐私三态、交互桌面门禁、安全直连一次回退、竖屏锁、指针跟随、窗口归属及剪贴板有效期。补齐 13 语并独立摘取 `e7534205ccb686c877cbb13d8ea7c5165eab8723`。
- 恢复个人构建、验包及签名专线，设置 1.7.13-1 / 15；对齐 Maven Central 429 镜像重试。

### Testing

- 隔离目录 `D:\CrossDesk-stage2-verify\sync1713-android-stage2b`。JDK 17、SDK 36.1、Build Tools 36.0.0 下双配置 Manifest 合并和 AAPT2 通过。以 `--limit-modules java.base,java.xml,java.logging` 各编译 63 份生产、7 份 JVM 测试和 12 份设备测试，JUnit 各 61/61。13 语各 528 个键，441 个字面引用齐全；320 dp、22/26 字号折叠摘要估算均不超 212 dp，保留展开全文。D8 双配置与 4 项构建脚本单测通过。
- 外部 JVM 监听器用例双配置各 42 项，#1140 仅吞鼠标按键按下与松开，三控件均绑定。JNI 计数替身及实际会话代码和 UI 方法片段：A-M01 两种顺序陈旧请求合计 0/40，5000/5001 ms、排队超时、并发认领、A-01/A-02、A38-M01/M02、面板与文件回调归属通过。
- NDK r28c API 26 编译桥接和按键映射对象，38 个 JNI 方法、JNI_OnLoad、4 个反向回调、3 个字段一致。MSVC 协议和视频管线单测通过；网络 24 项、隐私 8 项、固定 MiniRTC 双路径协商片段 20 项通过。
- 版本和本地化检查、15 份工作流与 111 段 Bash 语法、68 个输入逐一模拟触发及缓存摘要改变、专线独占推送、429 和非限流退出分支均通过。离线发布器 16/16，b14 实包验签通过，14→15 放行、同号及降级拒绝。正式签包、真机和线上验证未执行；最终提交元数据与验包样本结果见仓外交付报告。

### Notes

- 回滚点：`ac71e1cb181b950b3c5470cef28fa5c853fa0ef6`。在干净工作树执行 `git switch --recurse-submodules AsphyxiaChoke/sync-v1712-android-impl` 返回 b14，恢复 b15 用 `git switch --recurse-submodules AsphyxiaChoke/sync-v1713-android-impl`。以下为相对正式标签的文件清单。
- `.github/workflows/build-android-personal.yml`：恢复个人签包、补丁号 1、原生文件过滤与缓存键，并对齐 Maven Central 限流重试。
- `.github/workflows/build-cli.yml`：排除 Android 专线普通推送，沿用上游 cli-pack 文件名传递。
- `.github/workflows/build-mcp.yml`：排除 Android 专线普通推送，保留 MCP 标签语义。
- `.github/workflows/build.yml`：排除 Android 专线普通推送，保留上游版本校验与标签构建。
- `.github/workflows/check-versions.yml`：排除专线普通推送，保留全部标签和其他分支。
- `apps/android/README.md`：更新 b15 构建、验包、两种信令默认值、剪贴板和防穿透操作说明。
- `apps/android/app/build.gradle`：恢复双包名、品牌资源和个人构建资料生成。
- `apps/android/app/src/main/AndroidManifest.xml`：公共声明移除安装权限并使用品牌资源。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`：恢复自建更新入口及离线资料。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementInbox.java`：移除公告收件与缓存。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementText.java`：移除公告文本解析。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementView.java`：移除公告视图。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateChecker.java`：移除官方升级检查。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateInstaller.java`：移除官方更新下载、安装和中止链。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdatePackage.java`：移除官方包清单和安装文件处理。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`：恢复后台替换归属，保留三参光标回调。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/ClipboardSync.java`：按连接发布和撤销每段自动同步的有效授权。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/CrossDeskApplication.java`：仅在个人版启动清理更新缓存。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/KeyboardMappingDialog.java`：把已显示的映射弹窗交给活动按会话关闭。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/L10n.java`：提供完整回退原因。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：由词典生成 Android 键映射。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：分配置读取信令默认值，保留按服务器隔离、门禁、回退、窗口归属和映射恢复，清理官方入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MobileUi.java`：按包显示品牌，保留新交互图标。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：保留隐私代次、中继参数和剪贴板双向授权边界，移除公告与官方更新调用。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateApkProvider.java`：按 URI 向系统安装器提供已核验的缓存包。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateClient.java`：恢复 HTTPS 同源下载、长度与摘要核验。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateInstaller.java`：校验包名、安装序号和签名后请求系统安装。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManager.java`：恢复检查、下载、取消复用和撤权清理。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManifest.java`：恢复清单解析与安装序号比较。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：保留 Windows 交互桌面、代次与收件起算的 5 秒发送门禁，适配新可用性方法。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RecentConnections.java`：按服务器和设备分别存储三态隐私偏好。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RelayFallbackPolicy.java`：仅安全准入的纯直连终态可消费一次回退机会。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteOrientation.java`：在类内清理方向两键，保留设备隐私设置。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemotePrivacyScreen.java`：按报告新鲜度及交互状态确认隐私请求。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：恢复短通知及展开详情。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVersionCheck.java`：移除远端升级查询。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVideoView.java`：随 #1140 共享鼠标事件判定。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`：保留隐私菜单、显示器归属和索引 19 的按键映射，按 #1140 拦截控件鼠标按键。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionSignaling.java`：隔离身份与控制连接的状态。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionTarget.java`：校验会话、面板与显示器标识。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-de/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-es/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-fr/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-iw/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-ja/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-ko/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-pt/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-ru/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-tr/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values-vi/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/main/res/values/strings.xml`：由统一词典重新生成该语种的 Android 资源。
- `apps/android/app/src/official/res/values/app_branding.xml`：普通配置使用原包名对应的品牌与 api.crossdesk.cn 默认信令。
- `apps/android/app/src/personal/AndroidManifest.xml`：仅个人版声明安装权限与私有 Provider。
- `apps/android/app/src/personal/res/values-b+zh+Hans/app_branding.xml`：恢复个人版品牌资源。
- `apps/android/app/src/personal/res/values-b+zh+Hant/app_branding.xml`：恢复个人版品牌资源。
- `apps/android/app/src/personal/res/values/app_branding.xml`：个人品牌资源设自建默认信令 8.138.201.116。
- `apps/android/gradle.properties`：保持 1.7.13 基础版本并设安装序号 15。
- `apps/android/licenses/OPEN_SOURCE_NOTICE.txt`：说明自用分支与源码来源。
- `apps/android/native/rtc_bridge.cpp`：移除官方更新与公告桥接，恢复单次强制中继、网络路径和准入回调，保留键位映射。
- `apps/android/scripts/generate_notices.py`：按配置生成政策、源码版本和离线资料。
- `apps/android/test/android/java/cn/crossdesk/mobile/AnnouncementInboxTest.java`：随公告收件入口移除旧测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/AppUpdateCheckerTest.java`：随官方升级入口移除旧测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/PersonalUpdateInstrumentedTest.java`：恢复安装权限、Provider 和更新缓存设备测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/PrivacyConsentTest.java`：适配纯净版授权场景。
- `apps/android/test/android/java/cn/crossdesk/mobile/RelayNotificationTest.java`：覆盖折叠摘要与展开详情。
- `apps/android/test/android/java/cn/crossdesk/mobile/RemoteVersionCheckTest.java`：随远端升级入口移除旧测试。
- `apps/android/test/unit/java/cn/crossdesk/mobile/ClipboardSyncTest.java`：覆盖显示标识更新、重新授权和跨线程排队失效。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`：覆盖个人清单、环回下载及 b14 升 b15、同号和逆序判断。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：验证状态时效、单次认领和锁屏手动能力不能代替 Windows 交互桌面。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RelayFallbackPolicyTest.java`：覆盖路径、安全准入、代理和强制中继组合。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RemoteSessionNotificationTest.java`：以 13 语实际资源和纯 Java 宽度表验证折叠与展开文案。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionSignalingTest.java`：验证身份断开、重复 ID 和控制连接边界。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionTargetTest.java`：验证替换、控件和屏幕归属。
- `apps/android/test/verify_apk.py`：检查双配置信令地址和安装权限隔离，并核验个人来源、离线资料及 DEX。
- `apps/android/隐私政策.md`：中英说明默认自建信令、运营方、剪贴板、自建更新和撤权。
- `apps/harmony/entry/src/main/ets/mobile/LocalizationData.ets`：同步词典派生的德语 SRTP 文本。
- `apps/ios/CrossDeskMobile/Resources/de.lproj/Localizable.strings`：同步词典派生的德语 SRTP 文本。
- `docs/安卓自动中继回退.md`：对齐 ba4208abda6d 及传输协商和应用一次回退的边界。
- `docs/安卓自用版构建与交付.md`：更新 b15 同签交付、缓存、镜像与真机验收。
- `localization/catalog.json`：合并个人文案和 27 项越南语译文，保留德语 SRTP 修正。
- `progress.md`：保留 b14 全部记录并追加 b15 施工、验证及回滚依据。

## 2026-12-29 - Task: Android 1.7.14-1 第 1 批：隔离双配置、默认信令及个人更新

### What was done

恢复双包名和独立默认信令；个人版新装与恢复默认用 8.138.201.116:9099。剥离官方公告、更新及 DeskHub 入口，保留联网授权、个人 HTTPS 更新、红点与私有安装授权。保留官方挖孔区域、唤醒消息、焦点取消与麦克风恢复。

### Testing

隔离 JDK 17 限 java.base,java.xml,java.logging：双配置各 60 份生产、1 份 JVM 和 11 份设备测试源码编译通过，单测各 10/10。Manifest Merger、AAPT2 两包名与安装权限隔离通过。Java/C++ 40 对方法数量一致，移除公告事件 8，核对默认信令的读取与恢复。此批仍为官方 1.7.14 / 18，未访问生产。

### Notes

- 本批前回滚点：`2f1c4142f343f55614ba3b1f12e86336eff41862`；在本批提交为分支顶端且工作树干净时可用 `git revert --no-edit HEAD` 撤销本批。
- `apps/android/app/build.gradle`：按构建属性选择品牌、包名及清单。
- `apps/android/app/src/main/AndroidManifest.xml`：移除公共安装权限并改用配置品牌。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`：提供个人更新、许可和来源信息。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementInbox.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementText.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementView.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateChecker.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateInstaller.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdatePackage.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`：移除官方远端版本检查。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/CrossDeskApplication.java`：在启动时准备个人更新管理器。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：按配置读取信令，移除官方入口，接入个人 OTA 及授权管理。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MobileUi.java`：对齐纯净版界面资源。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：移除官方更新、公告 JNI 和监听，保留新版唤醒及显示签名。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateApkProvider.java`：受控共享已验证的安装包。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateClient.java`：限定 HTTPS 来源、下载大小与完整性。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateInstaller.java`：核对包身份、签名及安装授权。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManager.java`：管理自检、手检、下载与撤权。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManifest.java`：解析自建清单及个人安装版本。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：通知使用配置对应的应用名。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVersionCheck.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/app/src/official/res/values/app_branding.xml`：提供该配置的独立品牌或默认信令资源。
- `apps/android/app/src/personal/AndroidManifest.xml`：仅个人版加入安装权限与不可导出的 URI 提供器。
- `apps/android/app/src/personal/res/values-b+zh+Hans/app_branding.xml`：提供该配置的独立品牌或默认信令资源。
- `apps/android/app/src/personal/res/values-b+zh+Hant/app_branding.xml`：提供该配置的独立品牌或默认信令资源。
- `apps/android/app/src/personal/res/values/app_branding.xml`：提供该配置的独立品牌或默认信令资源。
- `apps/android/licenses/OPEN_SOURCE_NOTICE.txt`：对齐自用版开源说明。
- `apps/android/native/rtc_bridge.cpp`：保留新版唤醒与在线消息，清理官方公告和更新路径。
- `apps/android/scripts/generate_notices.py`：生成分配置离线资料及来源。
- `apps/android/test/android/java/cn/crossdesk/mobile/AnnouncementInboxTest.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/AppUpdateCheckerTest.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/test/android/java/cn/crossdesk/mobile/PersonalUpdateInstrumentedTest.java`：覆盖个人包授权与安装边界。
- `apps/android/test/android/java/cn/crossdesk/mobile/PrivacyConsentTest.java`：适配纯净版政策内容。
- `apps/android/test/android/java/cn/crossdesk/mobile/RemoteVersionCheckTest.java`：移除官方公告或检查更新的实现及相关测试。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`：恢复离线清单与更新行为测试。
- `apps/android/test/verify_apk.py`：回读权限、包名和离线资料。
- `apps/android/隐私政策.md`：交代个人信令、更新与权限范围。
- `progress.md`：追加本批操作、验证及回滚点。

## 2026-12-29 - Task: Android 1.7.14-1 第 2 批：恢复按设备隐私记忆和交互桌面门禁

### What was done

恢复设备隐私三态、Windows 显式 user-desktop 和收件时点 5 秒双时钟、代次撤销及原子认领。前后台显示跟随保持官方 isUserDesktop，保留 48 kHz 立体声、显示热插拔、静音、捕获、悬浮球和三项视频设置。

### Testing

双版隔离编译各 61 份生产、2 份 JVM、11 份设备测试，限模块 JUnit 各 30/30（隐私 20），另运行 VideoSettingsTest 各 3/3，覆盖三档应答、拒绝、超时及降帧后偏好。静态核对菜单 8/9/19、前后台桌面判定和立体声路径。实际会话与 JNI 计数联检在合并中继后执行。

### Notes

- 本批前回滚点：`cb4b6dbc64f6b049b60ed309737d51ffdcb33318`；在本批提交为分支顶端且工作树干净时可用 `git revert --no-edit HEAD` 撤销本批。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：合并独立隐私开关、设备设置复制及新版显示和静音初始化。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：恢复收件时钟、代次认领及当前显示器首帧校验。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyScreenMemory.java`：按连接、平台、报告时效决定自动恢复。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RecentConnections.java`：独立保存、清除设备隐私偏好。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteOrientation.java`：单独清除方向参数，保留隐私记忆。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemotePrivacyScreen.java`：限制待处理确认并保留显示跟随判定。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`：按目标状态操作隐私，避免沿用先前设备悬浮球坐标。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PrivacyScreenMemoryTest.java`：验证 Windows 阶段、收件有效期和竞态。
- `apps/android/test/android/java/cn/crossdesk/mobile/VideoSettingsTest.java`：对照三档偏好应答及降帧行为。
- `progress.md`：追加本批操作、验证及回滚点。


## 2026-12-29 - Task: Android 1.7.14-1 第 3 批：恢复安全直连单次中继回退与剪贴板显式授权门禁

### What was done

合并自动 ID 安全直连后首次 DISCONNECTED/FAILED 单次 `ForceUdpTcp` 回退与 A-01/A-02 拦截；补齐前后台交接、显示热插拔、键位/IME、文件选择与 300 秒超时的会话及屏幕归属校验；去除官方设置页及焦点恢复中 `CLIPBOARD_SYNC=true` 默认开启与持久化写回，保持单次会话显式授权（A38-M01/A38-M02）。

### Testing

双版隔离编译各 64 份生产、6 份 JVM 单测、12 份设备测试，限模块（`java.base,java.xml,java.logging`）JUnit 各 54/54 通过，`VideoSettingsTest` 各 3/3 通过；静态核对移除所有 `CLIPBOARD_SYNC` 持久化引用与默认开启文案，`ClipboardSyncTest` 适配新版 `RemoteDisplayResolutions.receive` 签名。

### Notes

- 本批前回滚点：`c131f9b605bf5a7f494fcd60a6091c8263a41cd4`；在本批提交为分支顶端且工作树干净时可用 `git revert --no-edit HEAD` 撤销本批。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`：承接后台单次中继切换、重置视频/显示状态与音频静音同步。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/ClipboardSync.java`：移除焦点自动开启参数，引入跨线程连续授权快照 `Automatic`。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/KeyboardMappingDialog.java`：返回对话框实例便于生命周期关闭。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/L10n.java`：提供统一中继重连提示文案入口。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`：去除设置页 `CLIPBOARD_SYNC` 默认持久化，落实单次会话剪贴板门禁、会话/屏幕归属校验、中继切换界面与前后台交接。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`：落地单次 `ForceUdpTcp` 回退、身份信令分离（A-01）、拒密与拦截规则（A-02）及剪贴板收发连续授权复核（A38-M02）。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RelayFallbackPolicy.java`：判定 ID 自动直连回退条件与终态单次触发。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`：区分保活与中继重连折叠/展开通知文案。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`：公开菜单关闭与动作归属核对，分辨率选择绑定 `SessionTarget`。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionSignaling.java`：区分身份信令等待与独立控制连接失败归属。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionTarget.java`：封装会话、控件与显示器标识归属比对。
- `apps/android/test/android/java/cn/crossdesk/mobile/RelayNotificationTest.java`：覆盖中继切换通知状态验证。
- `apps/android/test/unit/java/cn/crossdesk/mobile/ClipboardSyncTest.java`：验证 A38-M01 显示切换过期与 A38-M02 跨线程撤销不复借新授权。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RelayFallbackPolicyTest.java`：覆盖 A-01/A-02 回退允许与各类阻断边界。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionSignalingTest.java`：验证身份信令提交前后的失败路由。
- `apps/android/test/unit/java/cn/crossdesk/mobile/SessionTargetTest.java`：验证会话与显示器目标归属匹配。
- `progress.md`：追加本批操作、验证及回滚点。


## 2026-12-29 - Task: Android 1.7.14-1 第 4 批：合并 14 语本地化目录（含阿拉伯语）与 B-01 折叠通知验证

### What was done

合并 `localization/catalog.json` 至 1517 条 14 语种：补齐个人 27 条词条及“仅本次会话”剪贴板提示的阿拉伯语（`ar`）译文，保留德语 `SRTP aktiviert` 修正，清理 Android 平台清单 45 条已删官方入口词条并恢复个人 28 项（每语 552 键）；通过 `localization/generate.py` 统一重新生成 `LocalizationKeys.java`、14 份 Android `strings.xml` 及 iOS/Harmony 德语 SRTP 派生差异；更新 `RemoteSessionNotificationTest` 覆盖全部 14 语种（显式核验 `values-ar`）与 320 dp 屏 212 dp 折叠宽度预算（22/26 字号，仅使用 `java.base,java.xml,java.logging`，禁 `java.awt`）。

### Testing

`python -X utf8 -B localization/generate.py --check` 通过（1517 strings, 14 language variants）；双版隔离编译各 64 份生产、7 份 JVM 单测、12 份设备测试，限模块 JUnit 各 58/58 通过（含 `RemoteSessionNotificationTest` 14 语含阿语 `ترحيل…` 22/26 字号 132/156 dp ≤ 212 dp），`VideoSettingsTest` 各 3/3 通过；静态确认 459 项 Java `L10n` 直接引用零缺失、已删词条零残留。

### Notes

- 本批前回滚点：`768e26eeaa`（以实际提交为准，完整 SHA 见 `git log`）；在本批提交为分支顶端且工作树干净时可用 `git revert --no-edit HEAD` 撤销本批。
- `localization/catalog.json`：合并 14 语种个人词条、恢复剪贴板单次会话说明及德语 SRTP 修正，Android 平台清单 552 键。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`：生成器统一更新键映射。
- `apps/android/app/src/main/res/values*/strings.xml`（14 份，含 `values-ar`）：生成器统一更新各语种离线字符串。
- `apps/android/test/unit/java/cn/crossdesk/mobile/RemoteSessionNotificationTest.java`：扩展为 14 语种断言并显式检查 `values-ar` 与 212 dp 折叠预算。
- `apps/harmony/entry/src/main/ets/mobile/LocalizationData.ets`、`apps/ios/CrossDeskMobile/Resources/de.lproj/Localizable.strings`：生成器同步德语 `SRTP aktiviert` 差异。
- `progress.md`：追加本批操作、验证及回滚点。


## 2026-12-29 - Task: Android 1.7.14-1 第 5 批：锁定 1.7.14-1 b15、个人签包专线、回归测试与交付文档

### What was done

跳过已合入官方基线 `2f1c4142f343` 的 `#1140` 补丁并在全量门禁中执行三处防鼠标点击穿透与输入回归；更新 `apps/android/gradle.properties` 为 `1.7.14 / 15` 并保留个人流 `PATCH_NUMBER: '1'`，生成 `versionName=1.7.14-1`、`versionCode=15`；部署 `.github/workflows/build-android-personal.yml` 并在 `build.yml`、`build-cli.yml`、`build-mcp.yml`、`check-versions.yml` 排除 `AsphyxiaChoke/android-clean-apk` 普通推送（保留 `check-versions` 的 `tags: ["**"]` 及各流既有触发）；增强 `verify_apk.py` 双配置默认信令与官方零 OTA 清单校验；更新 `PersonalUpdateCoreTest` 覆盖 `b14 -> b15 (1.7.14-1)` 续版断言；同步更新 `apps/android/README.md`、`apps/android/隐私政策.md`、`docs/安卓自用版构建与交付.md` 及 `docs/安卓自动中继回退.md`。

### Testing

`python -X utf8 -B scripts/version.py check client --release v1.7.14-1-20261228` 与 `python -X utf8 -B localization/generate.py --check`（1517 strings, 14 language variants）均通过；双版隔离编译各 64 份生产、7 份 JVM 单测、12 份设备测试，限模块（`java.base,java.xml,java.logging`）JUnit 各 61/61 通过，`VideoSettingsTest` 各 3/3 通过，AAPT2 双版回读 `versionCode='15' versionName='1.7.14-1'`。后续在干净提交上执行全量离线交付门禁（JNI 40/40、原生 C++、AAPT2/D8/verify_apk、#1140、A-M01、A-01/A-02、A38-M01/M02、工作流 82/82 路径与发布器离线判定）。

### Notes

- 本批前回滚点：`d4c467546`（完整 SHA 见 `git log`）；在本批提交为分支顶端且工作树干净时可用 `git revert --no-edit HEAD` 撤销本批。
- `.github/workflows/build-android-personal.yml`：个人版 arm64 release/debug 构建、82/82 共享输入缓存摘要、Maven Central 429 切镜像重试与独立签名 job。
- `.github/workflows/build.yml`、`build-cli.yml`、`build-mcp.yml`、`check-versions.yml`：排除 `AsphyxiaChoke/android-clean-apk` 普通推送，保留其余分支、标签、PR 与手动/调用触发。
- `apps/android/gradle.properties`：设定基础版本 `1.7.14`、个人构建序号 `15`。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`：新增 b12→b13、b13→b14 与 b14→b15（`1.7.14-1`）升级判定单测。
- `apps/android/test/verify_apk.py`：新增双配置 `default_signaling_host` 资源校验与官方配置禁止声明 OTA 权限/Provider 校验。
- `apps/android/README.md`、`apps/android/隐私政策.md`、`docs/安卓自用版构建与交付.md`、`docs/安卓自动中继回退.md`：对齐 1.7.14-1 b15、三档视频策略、14 语种、剪贴板单次授权、MiniRTC `1bd859b1b92b` 及 82 项原生输入说明。
- `progress.md`：追加本批操作、验证及回滚点。
