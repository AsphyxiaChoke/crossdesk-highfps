#ifndef CROSSDESK_HOST_CAPABILITIES_H_
#define CROSSDESK_HOST_CAPABILITIES_H_

#include <string>

namespace crossdesk {

std::string GetHostMacAddress();
bool SupportsPowerActions();
// 成功为零，失败为 Windows 错误码。
unsigned long RequestHostPowerAction(bool restart);
bool SupportsYuv444Encoding();

}  // namespace crossdesk

#endif
