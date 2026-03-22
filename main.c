#define _WIN32_WINNT 0x0601

#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include "logger.h"

#define PORT 8080
#define BUFFER_SIZE 1024

typedef struct {
    OVERLAPPED overlapped;
    WSABUF buffer;
    char data[BUFFER_SIZE];
    SOCKET socket;
} io_context_t;

HANDLE iocp;

// ===== Worker =====
DWORD WINAPI worker(LPVOID arg) {   
    size_t param = (size_t)arg;
    printf("param: %zu\n", param);

    DWORD bytesTransferred;
    ULONG_PTR completionKey;
    OVERLAPPED* overlapped;

    while (1) {
        printf("before  GetQueuedCompletionStatus param: %zu\n", param);
        BOOL ok = GetQueuedCompletionStatus(
            iocp,
            &bytesTransferred,
            &completionKey,
            &overlapped,
            INFINITE
        );
        printf("after  GetQueuedCompletionStatus param: %zu\n", param);

        io_context_t* ctx = (io_context_t*)overlapped;

        if (!ok || bytesTransferred == 0) {
            closesocket(ctx->socket);
            printf("free\n");
            free(ctx);
            continue;
        }

        // echo обратно
        WSABUF buf;
        buf.buf = ctx->data;
        buf.len = bytesTransferred;

        DWORD sent;
        printf("before  WSASend param: %zu\n", param);
        WSASend(ctx->socket, &buf, 1, &sent, 0, NULL, NULL);
        printf("after  WSASend param: %zu\n", param);

        // снова слушаем
        ZeroMemory(&ctx->overlapped, sizeof(OVERLAPPED));
        ctx->buffer.buf = ctx->data;
        ctx->buffer.len = BUFFER_SIZE;

        DWORD flags = 0;
        printf("before  WSARecv param: %zu\n", param);
        WSARecv(ctx->socket, &ctx->buffer, 1, NULL, &flags, &ctx->overlapped, NULL);
        printf("after  WSARecv param: %zu\n", param);
    }

    return 0;
}

// void log(const char * format, void * param) {
//     SYSTEMTIME st;
//     GetLocalTime(&st);
//     printf(format, param);
// }

int main(void) {
    DWORD threadId = GetCurrentThreadId(); 
    printf("main threadId: %lu\n", threadId);
    
    WSADATA wsa;
    int isSartup = WSAStartup(MAKEWORD(2,2), &wsa); // ret 0 if successful
    if(0 != isSartup) return 1;

    iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);

    // пул потоков
    for (size_t i = 0; i < 2; i++) {
        CreateThread(NULL, 0, worker, (LPVOID)i, 0, NULL);
    }

    SOCKET server = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    bind(server, (struct sockaddr*)&addr, sizeof(addr));
    listen(server, SOMAXCONN);

    printf("IOCP Echo Server started on port %d\n", PORT);

    while (1) {
        printf("before accept\n");
        SOCKET client = accept(server, NULL, NULL);
        printf("after accept\n");

        // делаем асинхронным
        printf("before CreateIoCompletionPort\n");
        CreateIoCompletionPort((HANDLE)client, iocp, 0, 0);
        printf("after CreateIoCompletionPort\n");

        printf("malloc\n");
        io_context_t* ctx = (io_context_t*)malloc(sizeof(io_context_t));
        ZeroMemory(ctx, sizeof(io_context_t));

        ctx->socket = client;
        ctx->buffer.buf = ctx->data;
        ctx->buffer.len = BUFFER_SIZE;

        DWORD flags = 0;

        printf("before  WSARecv main\n");
        WSARecv(client, &ctx->buffer, 1, NULL, &flags, &ctx->overlapped, NULL);
        printf("after  WSARecv main\n");
    }

    closesocket(server);
    WSACleanup();
    return 0;
}