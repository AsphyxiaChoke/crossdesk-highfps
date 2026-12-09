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
