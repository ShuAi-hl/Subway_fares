#include "main.h"
#include <netdb.h>
#include <sys/time.h>

// 当天已处理的设备名（用于跨天自动切换）
static char s_cur_topic[32] = {0};

// 完整发送一段数据，处理 TCP 部分发送的情况
static int send_all(int sock, const char *buf, int len)
{
    int sent = 0;
    while (sent < len) {
        int n = send(sock, buf + sent, len - sent, 0);
        if (n <= 0)
            return -1;
        sent += n;
    }
    return 0;
}

// 发送 HTTP 请求，响应内容写入 resp（resp 以 '\0' 结尾）
// method: "GET" / "POST"；path: 含 query 的路径；body: POST 报文（GET 传 NULL）
static int bemfa_http(const char *host, const char *method,
                      const char *path, const char *body,
                      char *resp, int resp_size)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return -1;

    // 域名解析
    struct hostent *he = gethostbyname(host);
    if (he == NULL || he->h_addr_list[0] == NULL) {
        close(sock);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(80);
    memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

    // 设置收发超时，避免网络异常时卡死
    struct timeval tv;
    tv.tv_sec = 5;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(sock);
        return -1;
    }

    // 构造请求
    char req[8192];
    int len;
    if (body != NULL) {
        len = snprintf(req, sizeof(req),
                       "%s %s HTTP/1.1\r\n"
                       "Host: %s\r\n"
                       "Content-Type: application/json; charset=utf-8\r\n"
                       "Content-Length: %d\r\n"
                       "Connection: close\r\n"
                       "\r\n"
                       "%s",
                       method, path, host, (int)strlen(body), body);
    } else {
        len = snprintf(req, sizeof(req),
                       "%s %s HTTP/1.1\r\n"
                       "Host: %s\r\n"
                       "Connection: close\r\n"
                       "\r\n",
                       method, path, host);
    }

    if (send_all(sock, req, len) < 0) {
        close(sock);
        return -1;
    }

    // 读取响应
    int total = 0;
    int n;
    while (total < resp_size - 1 &&
           (n = recv(sock, resp + total, resp_size - 1 - total, 0)) > 0) {
        total += n;
    }
    resp[total] = '\0';

    close(sock);
    return 0;
}

// URL 编码（用于 GET 的 msg 参数）
static void url_encode(const char *src, char *dst, int dst_size)
{
    static const char hex[] = "0123456789ABCDEF";
    int i = 0, j = 0;
    while (src[i] != '\0' && j < dst_size - 4) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            dst[j++] = (char)c;
        } else {
            dst[j++] = '%';
            dst[j++] = hex[c >> 4];
            dst[j++] = hex[c & 0x0F];
        }
        i++;
    }
    dst[j] = '\0';
}

// 判断响应是否成功（code == 0）
static int response_ok(const char *resp)
{
    return (strstr(resp, "\"code\":0") != NULL ||
            strstr(resp, "\"code\": 0") != NULL);
}

// 判断是否是本程序管理的设备名（log + 8 位日期）
static int is_log_topic(const char *t)
{
    int i;
    if (strncmp(t, "log", 3) != 0 || strlen(t) != 11)
        return 0;
    for (i = 3; i < 11; i++) {
        if (t[i] < '0' || t[i] > '9')
            return 0;
    }
    return 1;
}

// 生成当天设备名，如 log20261214
static void get_today_topic(char *out, int size)
{
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    strftime(out, size, "log%Y%m%d", tm);
}

// 上报消息：GET http://apis.bemfa.com/va/sendMessage
static int Bemfa_Push(const char *topic, const char *msg)
{
    char enc[3072];
    url_encode(msg, enc, sizeof(enc));

    char path[4096];
    snprintf(path, sizeof(path),
             "/va/sendMessage?uid=%s&topic=%s&type=%d&msg=%s",
             BEMFA_UID, topic, BEMFA_TYPE, enc);

    char resp[4096];
    if (bemfa_http("apis.bemfa.com", "GET", path, NULL, resp, sizeof(resp)) < 0)
        return -1;

    if (!response_ok(resp)) {
        printf("[巴法云] 推送失败: %s\n", resp);
        return -1;
    }
    return 0;
}

// 创建主题：POST http://pro.bemfa.com/vs/web/v2/createTopic
static int Bemfa_CreateTopic(const char *topic)
{
    char body[1024];
    snprintf(body, sizeof(body),
             "{\"uid\":\"%s\",\"type\":%d,\"topic\":\"%s\",\"name\":\"%s\","
             "\"secretID\":\"%s\",\"secretKey\":\"%s\"}",
             BEMFA_UID, BEMFA_TYPE, topic, topic,
             BEMFA_SECRET_ID, BEMFA_SECRET_KEY);

    char resp[4096];
    if (bemfa_http("pro.bemfa.com", "POST", "/vs/web/v2/createTopic",
                   body, resp, sizeof(resp)) < 0)
        return -1;

    // 设备已存在(40006)也视为成功
    if (response_ok(resp) || strstr(resp, "40006") != NULL)
        return 0;

    printf("[巴法云] 创建设备失败(%s): %s\n", topic, resp);
    return -1;
}

// 删除主题：POST http://pro.bemfa.com/v1/deleteTopic
static int Bemfa_DeleteTopic(const char *topic)
{
    char body[512];
    snprintf(body, sizeof(body),
             "{\"uid\":\"%s\",\"topic\":\"%s\",\"type\":%d}",
             BEMFA_UID, topic, BEMFA_TYPE);

    char resp[4096];
    if (bemfa_http("pro.bemfa.com", "POST", "/v1/deleteTopic",
                   body, resp, sizeof(resp)) < 0)
        return -1;

    if (!response_ok(resp)) {
        printf("[巴法云] 删除设备失败(%s): %s\n", topic, resp);
        return -1;
    }
    return 0;
}

// 查询所有主题：GET http://apis.bemfa.com/vb/api/v2/allTopic
static int Bemfa_QueryTopics(char *resp, int resp_size)
{
    char path[512];
    snprintf(path, sizeof(path),
             "/vb/api/v2/allTopic?openID=%s&type=%d",
             BEMFA_UID, BEMFA_TYPE);

    return bemfa_http("apis.bemfa.com", "GET", path, NULL, resp, resp_size);
}

// 从查询结果中删除超过 7 天的设备
static void delete_expired(const char *resp)
{
    char valid[7][32];
    time_t now = time(NULL);
    int i, k;

    // 生成最近 7 天的合法设备名（含今天）
    for (i = 0; i < 7; i++) {
        time_t t = now - i * 24 * 3600;
        struct tm *tm = localtime(&t);
        strftime(valid[i], sizeof(valid[i]), "log%Y%m%d", tm);
    }

    const char *p = resp;
    while ((p = strstr(p, "\"topic\"")) != NULL) {
        p += 7;                     // 跳过 "topic"
        const char *colon = strchr(p, ':');
        if (colon == NULL) break;
        const char *q = strchr(colon, '"');
        if (q == NULL) break;
        q++;                        // 指向值首字符
        char topic[128];
        int n = 0;
        while (q[n] != '\0' && q[n] != '"' && n < (int)sizeof(topic) - 1) {
            topic[n] = q[n];
            n++;
        }
        topic[n] = '\0';
        p = q + n;                  // 继续扫描后续内容

        if (!is_log_topic(topic))
            continue;

        // 是否在最近 7 天名单内
        int keep = 0;
        for (k = 0; k < 7; k++) {
            if (strcmp(topic, valid[k]) == 0) {
                keep = 1;
                break;
            }
        }
        if (!keep) {
            printf("[巴法云] 删除过期设备: %s\n", topic);
            Bemfa_DeleteTopic(topic);
        }
    }
}

// 查询并删除超过 7 天的设备
static void bemfa_cleanup(void)
{
    char resp[16384];

    if (Bemfa_QueryTopics(resp, sizeof(resp)) == 0) {
        delete_expired(resp);
    } else {
        printf("[巴法云] 查询设备列表失败\n");
    }
}

// 启动维护：删除 7 天前设备 + 创建当天设备
int Bemfa_Init(void)
{
    printf("[巴法云] 启动中...\n");
    bemfa_cleanup();

    get_today_topic(s_cur_topic, sizeof(s_cur_topic));
    printf("[巴法云] 创建当天设备: %s\n", s_cur_topic);
    Bemfa_CreateTopic(s_cur_topic);

    return 0;
}

// 上报消息（自动使用当天设备，跨天自动建设备并清理旧设备）
int Bemfa_Send(const char *msg)
{
    char topic[32];
    get_today_topic(topic, sizeof(topic));

    // 跨天：清理旧设备 + 切换到新设备名并创建
    if (strcmp(topic, s_cur_topic) != 0) {
        strcpy(s_cur_topic, topic);
        bemfa_cleanup();
        printf("[巴法云] 创建当天设备: %s\n", topic);
        Bemfa_CreateTopic(topic);
    }

    return Bemfa_Push(topic, msg);
}
