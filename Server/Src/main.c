#include "main.h"

int main()
{
    CleanOldLogs();      // 清理超过7天的本地日志
    Bemfa_Init();        // 巴法云设备维护：删除7天前设备并创建当天设备
    Server_Init();       // 启动服务器，接收客户端消息

    return 0;
}