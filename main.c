#define _WIN32_WINNT 0x0601

#include <winsock2.h>
#include <windows.h>
#include <stdio.h>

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
    (void)arg;

    DWORD bytes;
    ULONG_PTR key;
    OVERLAPPED* overlapped;

    while (1) {
        BOOL ok = GetQueuedCompletionStatus(
            iocp,
            &bytes,
            &key,
            &overlapped,
            INFINITE
        );

        io_context_t* ctx = (io_context_t*)overlapped;

        if (!ok || bytes == 0) {
            closesocket(ctx->socket);
            free(ctx);
            continue;
        }

        // echo обратно
        WSABUF buf;
        buf.buf = ctx->data;
        buf.len = bytes;

        DWORD sent;
        WSASend(ctx->socket, &buf, 1, &sent, 0, NULL, NULL);

        // снова слушаем
        ZeroMemory(&ctx->overlapped, sizeof(OVERLAPPED));
        ctx->buffer.buf = ctx->data;
        ctx->buffer.len = BUFFER_SIZE;

        DWORD flags = 0;
        WSARecv(ctx->socket, &ctx->buffer, 1, NULL, &flags, &ctx->overlapped, NULL);
    }

    return 0;
}

int main() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);

    // пул потоков
    for (int i = 0; i < 4; i++) {
        CreateThread(NULL, 0, worker, NULL, 0, NULL);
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
        SOCKET client = accept(server, NULL, NULL);

        // делаем асинхронным
        CreateIoCompletionPort((HANDLE)client, iocp, 0, 0);

        io_context_t* ctx = (io_context_t*)malloc(sizeof(io_context_t));
        ZeroMemory(ctx, sizeof(io_context_t));

        ctx->socket = client;
        ctx->buffer.buf = ctx->data;
        ctx->buffer.len = BUFFER_SIZE;

        DWORD flags = 0;

        // стартуем async recv
        WSARecv(client, &ctx->buffer, 1, NULL, &flags, &ctx->overlapped, NULL);
    }

    closesocket(server);
    WSACleanup();
    return 0;
}