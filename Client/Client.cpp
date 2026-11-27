#include <Windows.h>
#include <winsock.h>
#include <cstdio>
#include <cstring>
#include <locale.h>

#pragma comment(lib, "ws2_32.lib")

int main() {
  setlocale(0, "ru");

  WSADATA ws_data;
  if (WSAStartup(MAKEWORD(2, 2), &ws_data) != 0) {
    printf("WSAStartup failed\n");
    return 1;
  }

  SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
  if (s == INVALID_SOCKET) {
    printf("socket failed: %d\n", WSAGetLastError());
    WSACleanup();
    return 1;
  }

  sockaddr_in server_addr{};
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
  server_addr.sin_port = htons(12345);

  // Для UDP connect() не устанавливает соединение,
  // а просто запоминает адрес по умолчанию.
  // Можно и не вызывать — тогда используем sendto/recvfrom.
  if (connect(s, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
    printf("connect failed: %d\n", WSAGetLastError());
    closesocket(s);
    WSACleanup();
    return 1;
  }
  printf("UDP-клиент готов\n");

  const char* msg = "Hello from Client!";
  int msg_len = (int)strlen(msg);

  // После connect можно использовать send() вместо sendto()
  int sent = send(s, msg, msg_len, 0);
  if (sent == SOCKET_ERROR) {
    printf("send failed: %d\n", WSAGetLastError());
    closesocket(s);
    WSACleanup();
    return 1;
  }
  printf("Отправлено (%d байт): %s\n", sent, msg);

  DWORD timeout = 3000; 
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

  char buff[1024];
  int n = recv(s, buff, sizeof(buff) - 1, 0);
  if (n == SOCKET_ERROR) {
    printf("recv failed (timeout?): %d\n", WSAGetLastError());
  }
  else {
    buff[n] = '\0';
    printf("Получено (%d байт): %s\n", n, buff);
  }

  closesocket(s);
  WSACleanup();
  return 0;
}