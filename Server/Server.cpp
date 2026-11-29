#include <Windows.h>
#include <winsock.h>
#include <cstdio>
#include <cstring>
#include <locale.h>

#pragma comment(lib, "ws2_32.lib")

#define STUDENT_ID 99
#define PORT (20000 + STUDENT_ID)

struct MessageInfo {
  int BUFF_SIZE;
  int SEND_COUNT;
};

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
  server_addr.sin_port = htons(PORT);

  if (bind(s, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
    printf("bind failed: %d\n", WSAGetLastError());
    closesocket(s);
    WSACleanup();
    return 1;
  }

  printf("UDP-сервер слушает порт %d...\n", PORT);

  struct MessageInfo msgi{};

  char buff[4096];
  sockaddr_in client_addr{};
  int client_addr_len = sizeof(client_addr);

  int n = recvfrom(s, (char*)&msgi, sizeof(MessageInfo), 0,
    (sockaddr*)&client_addr, &client_addr_len);
  if (n == SOCKET_ERROR) {
    printf("recvfrom failed: %d\n", WSAGetLastError());
    return 1;
  }
  printf("[From Client] Получена информация о формате сообщений: %d B, %d отправок\n", msgi.BUFF_SIZE, msgi.SEND_COUNT);

  sendto(s, (const char*)&msgi, sizeof(MessageInfo), 0, (sockaddr*)&client_addr, client_addr_len);
  printf("----> Эхо отправлено\n");

  for (int i = 0; i < msgi.SEND_COUNT; i++) {
    int n = recvfrom(s, buff, msgi.BUFF_SIZE, 0, (sockaddr*)&client_addr, &client_addr_len);
    if (n == SOCKET_ERROR) {
      printf("----> Ошибка при получении %d\n", WSAGetLastError());
      continue;
    }

    for (int i = 0; i < msgi.BUFF_SIZE; i++) {
      printf("%c", buff[i]);
    }
    printf("\n----> Отправка сообщения\n");
    sendto(s, buff, msgi.BUFF_SIZE, 0, (sockaddr*)&client_addr, client_addr_len);
  }

  closesocket(s);
  WSACleanup();
  return 0;
}