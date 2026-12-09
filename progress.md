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
