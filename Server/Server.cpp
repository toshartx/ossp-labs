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
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(12345);

  if (bind(s, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
    printf("bind failed: %d\n", WSAGetLastError());
    closesocket(s);
    WSACleanup();
    return 1;
  }

  printf("UDP-сервер слушает порт 12345...\n");

  char buff[1024];
  sockaddr_in client_addr{};
  int client_addr_len = sizeof(client_addr);

  int n = recvfrom(s, buff, sizeof(buff) - 1, 0,
    (sockaddr*)&client_addr, &client_addr_len);
  if (n == SOCKET_ERROR) {
    printf("recvfrom failed: %d\n", WSAGetLastError());
    closesocket(s);
    WSACleanup();
    return 1;
  }

  buff[n] = '\0';
  printf("Получено (%d байт): %s\n", n, buff);

  sendto(s, buff, n, 0, (sockaddr*)&client_addr, client_addr_len);
  printf("Эхо отправлено\n");

  closesocket(s);
  WSACleanup();
  return 0;
}