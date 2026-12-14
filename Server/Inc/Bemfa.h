#ifndef BEMFA_H
#define BEMFA_H

// ==================== 巴法云账号配置 ====================
#define BEMFA_UID         "4adbce2cf20f4b7ea4f8ceabc6444a0b"   // 用户私钥（UID）
#define BEMFA_SECRET_ID   "be_yUTMyIjM3kzNx8VMxcTO4MD"         // API 密钥对 ID
#define BEMFA_SECRET_KEY  "vPdbFj89nn712EGQbV8Mrep3mmnXK5gS"   // API 密钥对 Key
#define BEMFA_TYPE        3                                    // 3 = TCP 协议设备

// 启动时维护：删除 7 天前的设备 + 创建当天设备
int Bemfa_Init(void);

// 上报消息到巴法云（自动使用当天设备，跨天自动建设备）
int Bemfa_Send(const char *msg);

#endif // BEMFA_H
