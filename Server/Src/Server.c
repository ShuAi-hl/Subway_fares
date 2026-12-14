#define _GNU_SOURCE
#define  _POSIX_C_SOURCE

#include "main.h"

char buf[1024] = {0};

int Server_Init()
{
    int socketfd = socket(AF_INET,SOCK_STREAM,0);
    if(socketfd == -1)
    {
        printf("创建套接字失败\n");
        return -1;
    }
 
    // 绑定
    struct sockaddr_in serveraddr;
    serveraddr.sin_family = AF_INET;
    serveraddr.sin_port = htons(SERVERPORT);
    serveraddr.sin_addr.s_addr = inet_addr(SERVERADDR);

    int ret = bind(socketfd, (struct sockaddr *)&serveraddr, sizeof(struct sockaddr_in));
    if(ret == -1)
    {
        perror("bind error");
        return -1;
    }

    // 监听
    ret = listen(socketfd, 10);
    if(ret == -1)
    {
        perror("listen error");
        return -1;
    }

    // 接受连接
    struct sockaddr_in clientaddr;
    int len = sizeof(struct sockaddr_in);
    printf("等待客户端连接...\n");

    int newfd = accept(socketfd, (struct sockaddr *)&clientaddr, &len);
    if(newfd == -1)
    {
        perror("accept error");
        return -1;
    }
    else
        printf("客户端连接成功\n");
    
    while(1)
    {
        memset(buf, 0, sizeof(buf));
        recv(newfd, buf, sizeof(buf), 0);
        printf("客户端发送的数据: %s\n", buf);
        
        if(strncmp(buf, "ID", 2) == 0)
        {
            TimeLog(buf);
            Bemfa_Send(buf);
        }
        if(strcmp(buf, "exit") == 0)
        {
            printf("客户端请求退出\n");
            break;
        }
    }

    close(newfd);
    close(socketfd);
    return 0;
}