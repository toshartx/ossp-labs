#include <Windows.h>
#include <winsock.h>
#include <cstdio>
#include <cstring>
#include <locale.h>
#include <iostream>

#pragma comment(lib, "ws2_32.lib")

#define STUDENT_ID 99
#define PORT (20000 + STUDENT_ID)

struct MessageInfo {
  int BUFF_SIZE;
  int SEND_COUNT;
};

int main() {
  setlocale(0, "ru");

  struct MessageInfo msgi { };

  printf("--------------- Подготовка клиента -------------\n");
  printf("Выберите размер сообщения (1 - 64 B, 2 - 1000 B): ");
  int choice;
  std::cin >> choice;
  msgi.BUFF_SIZE = (choice == 2) ? 1000 : 64;

  printf("Выберите количество отправок (1 - 100, 2 - 500): ");
  std::cin >> choice;
  msgi.SEND_COUNT = (choice == 2) ? 500 : 100;

  printf("\nРазмер: %d Б, отправок: %d\n\n", msgi.BUFF_SIZE, msgi.SEND_COUNT);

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
  server_addr.sin_port = htons(PORT);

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

  int sndbuf = 1 << 20;
  setsockopt(s, SOL_SOCKET, SO_SNDBUF, (const char*)&sndbuf, sizeof(sndbuf));

  DWORD timeout = 15000;
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
  
  char data[4096];
  char buff[4096];

  int msgi_sent = send(s, (const char*)&msgi, sizeof(msgi), 0);
  if (msgi_sent == SOCKET_ERROR) {
    printf("Ошибка при отправке формата сообщения!\n");
  }

  if (recv(s, buff, sizeof(msgi), 0) == SOCKET_ERROR) {
    printf("recv error: %d\n", WSAGetLastError());
  }

  printf("Удостоверение получено!\n");

  LARGE_INTEGER start, end, freq;
  QueryPerformanceCounter(&start);
  QueryPerformanceFrequency(&freq);

  int echoed = 0, mismatch = 0, timedout = 0;

  
  for (int i = 0; i < msgi.BUFF_SIZE; i++) data[i] = (char)('A' + (i % 26));

  for (int i = 0; i < msgi.SEND_COUNT; i++) {
    if (send(s, data, msgi.BUFF_SIZE, 0) == SOCKET_ERROR) {
      printf("Ошибка на отправке %d\n", i);
      break;
    }

    int n = recv(s, buff, msgi.BUFF_SIZE, 0);

    if (n == SOCKET_ERROR) {
      timedout++;
      continue;
    }

    if (n == msgi.BUFF_SIZE && memcmp(buff, data, msgi.BUFF_SIZE) == 0) {
      echoed++;
      buff[n] = '\0';
      printf("[From Server] Получено такое же сообщение (%d байт): %s\n", n, buff);
    }
    else {
      mismatch++;
    }
  }

  QueryPerformanceCounter(&end);
  double time_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart;

  printf("\n------------ Статистика -------------\n");
  printf("Сообщений доставлено ------------> %d / %d\n", echoed, msgi.SEND_COUNT);
  printf("Время отправки получения --------> %2.f ms\n", time_ms);

  closesocket(s);
  WSACleanup();
  return 0;
}