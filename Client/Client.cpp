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

  DWORD timeout = 1000;
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
  
  char data[4096];
  char buff[4096];

  MessageInfo net_msgi;
  net_msgi.BUFF_SIZE = htonl(msgi.BUFF_SIZE);
  net_msgi.SEND_COUNT = htonl(msgi.SEND_COUNT);
  send(s, (const char*)&net_msgi, sizeof(net_msgi), 0);

  int hs = recv(s, buff, sizeof(msgi), 0);
  if (hs == SOCKET_ERROR) {
    int err = WSAGetLastError();
    if (err == WSAECONNRESET || err == WSAETIMEDOUT) {
      printf("Сервер недоступен (ошибка %d). Завершение.\n", err);
    }
    else {
      printf("recv error: %d\n", err);
    }
    closesocket(s);
    WSACleanup();
    return 1;  
  }

  printf("Удостоверение получено!\n");

  LARGE_INTEGER freq;
  QueryPerformanceFrequency(&freq);

  LARGE_INTEGER t_total_start, t_total_end;
  QueryPerformanceCounter(&t_total_start);

  int echoed = 0, mismatch = 0, timedout = 0;
  double sum_rtt = 0.0, min_rtt = 1e9, max_rtt = 0.0;
  
  for (int i = 0; i < msgi.BUFF_SIZE; i++) data[i] = (char)('A' + (i % 26));

  for (int i = 0; i < msgi.SEND_COUNT; i++) {
    LARGE_INTEGER t1, t2;
    QueryPerformanceCounter(&t1);

    if (send(s, data, msgi.BUFF_SIZE, 0) == SOCKET_ERROR) {
      printf("Ошибка на отправке %d\n", i);
      break;
    }

    int n = recv(s, buff, msgi.BUFF_SIZE, 0);
    QueryPerformanceCounter(&t2);

    if (n == SOCKET_ERROR) {
      int err = WSAGetLastError();
      if (err == WSAETIMEDOUT) { timedout++; continue; }
      printf("recv error: %d\n", err);
      break;
    }

    double rtt = (double)(t2.QuadPart - t1.QuadPart) * 1000.0 / freq.QuadPart;
    sum_rtt += rtt;
    min_rtt = (std::min)(min_rtt, rtt);
    max_rtt = (std::max)(max_rtt, rtt);

    if (n == msgi.BUFF_SIZE && memcmp(buff, data, msgi.BUFF_SIZE) == 0) {
      echoed++;
      if (n < (int)sizeof(buff)) buff[n] = '\0';
      // Выводим только первые 3 сообщения, чтобы не искажать замеры
      if (i < 3) {
        printf("[From Server] Получено такое же сообщение (%d байт): %s\n",
          n, buff);
      }
    }
    else {
      mismatch++;
    }
  }

  QueryPerformanceCounter(&t_total_end);
  double time_ms = (double)(t_total_end.QuadPart - t_total_start.QuadPart) * 1000.0 / freq.QuadPart;

  printf("\n------------ Статистика -------------\n");
  printf("Сообщений доставлено ------------> %d / %d\n", echoed, msgi.SEND_COUNT);
  printf("Не совпало ----------------------> %d\n", mismatch);
  printf("Тайм-аутов ----------------------> %d\n", timedout);
  printf("Полное время --------------------> %.2f ms\n", time_ms);
  if (echoed > 0) {
    printf("RTT средний ---------------------> %.3f ms\n", sum_rtt / echoed);
    printf("RTT мин -------------------------> %.3f ms\n", min_rtt);
    printf("RTT макс ------------------------> %.3f ms\n", max_rtt);
    printf("RTT (полный цикл / N) -----------> %.3f ms\n", time_ms / echoed);
  }

  closesocket(s);
  WSACleanup();
  return 0;
}