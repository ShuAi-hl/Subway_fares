#include "main.h"

#include <dirent.h>
#include <sys/stat.h>

// 清理超过7天的日志
void CleanOldLogs() 
{
    DIR *dir = opendir(".");
    struct dirent *entry;
    time_t now = time(NULL);
    const int max_age_days = 7;

    if (!dir) return;

    while ((entry = readdir(dir)) != NULL) 
    {
        // 匹配 log_YYYY-MM-DD.txt 格式
        if (strncmp(entry->d_name, "log_", 4) == 0 && strstr(entry->d_name, ".txt")) 
        {
            struct stat st;
            if (stat(entry->d_name, &st) == 0) 
            {
                // 计算文件存在了多少天
                double diff_secs = difftime(now, st.st_mtime);
                if (diff_secs > (max_age_days * 24 * 3600)) 
                {
                    printf("正在删除过期日志: %s\n", entry->d_name);
                    remove(entry->d_name); // 删除文件
                }
            }
        }
    }
    closedir(dir);
}

void TimeLog(char *str)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    
    // 假设你生成的日期文件名
    char filename[64];
    strftime(filename, sizeof(filename), "log_%Y-%m-%d.txt", tm_info);

    char time_str[20];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);

    FILE *fp = fopen(filename, "a");

    fprintf(fp, "[%s] %s\n", time_str, str);
    fclose(fp);
}
