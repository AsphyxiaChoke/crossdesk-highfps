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
