# 手动更换 CrossDesk 自用版

确认两端没有进行中的会话和文件传输，备份原程序包和数据。Windows 安装版需备份：

- `%APPDATA%\CrossDesk`：当前 Windows 用户的漫游资料。
- `%LOCALAPPDATA%\CrossDesk\cache`：当前 Windows 用户的 `config.ini`、`recent_servers`、连接历史和 `deskhub.json` 分组。
- `%ProgramData%\CrossDeskUnattended`：启用无人值守时备份本机的共享身份和配置，由管理员处理并保留原访问权限（管理员与 SYSTEM）。

从分发方取得完整安装包或便携包。安装版使用同架构安装包覆盖原目录；便携版在关闭程序后更换同一目录下的完整程序文件，保留 `data`。不要只替换 `CrossDesk.exe`。

回滚时先换回备份的完整程序包。确需恢复数据时，退出客户端，以原 Windows 用户在原机器还原两份用户目录；便携版将 `data` 还原到原目录。无人值守资料由管理员在服务停止时还原到原机器的原路径，保留原访问权限。

[自用版使用与验收](自用纯净版使用与验收.md) 包含安装版、便携版、服务和旧配置的复核步骤。关于页可查看本机版本和构建标识，或导出本地诊断 ZIP。

保留的 `version_checker_test` 与 `update_checker_test` 独立验证旧清单解析等逻辑。对应模块不随桌面包运行或安装。
