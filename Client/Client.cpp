#include <Windows.h>
#include <winsock.h>
#include <cstdio>
#include <cstring>
#include <locale.h>
#include <iostream>

#pragma comment(lib, "ws2_32.lib")

#pragma pack(push, 1)
struct FragHeader {
  uint32_t message_id;
  uint32_t total_len;      
  uint32_t fragment_index;  
  uint32_t fragment_len;    
};
#pragma pack(pop)

#define STUDENT_ID 99
#define FRAG_PAYLOAD 1200

int send_message(SOCKET s, const char* data, uint32_t msg_id, int total_len) {
  int offset = 0;
  uint32_t frag_index = 0;

  while (offset < total_len) {
    int payload_len = min(FRAG_PAYLOAD, total_len - offset);

    char packet[sizeof(FragHeader) + FRAG_PAYLOAD];
    FragHeader hdr;
    hdr.message_id = htonl(msg_id);
    hdr.total_len = htonl((uint32_t)total_len);
    hdr.fragment_index = htonl(frag_index);
    hdr.fragment_len = htonl((uint32_t)payload_len);
    memcpy(packet, &hdr, sizeof(hdr));
    memcpy(packet + sizeof(hdr), data + offset, payload_len);

    int packet_len = (int)sizeof(hdr) + payload_len;

    // После connect можно использовать send() вместо sendto()
    int sent = send(s, packet, packet_len, 0);
    if (sent == SOCKET_ERROR) {
      printf("send failed: %d\n", WSAGetLastError());
      return -1;
    }

    printf("Отправлен фрагмент %u: %d байт (offset %d)\n",
      frag_index, payload_len, offset);

    offset += payload_len;
    frag_index++;
  }
}

int main() {
  setlocale(0, "ru");

  int PORT = 20000 + STUDENT_ID;
  int BUFF_SIZE = 64;
  int SEND_COUNT = 100;

  printf("--------------- Подготовка клиента -------------\n");
  printf("Выберите размер сообщения (1 - 64 B, 2 - 4096 B): ");
  int choice;
  std::cin >> choice;
  BUFF_SIZE = (choice == 2) ? 4096 : 64;

  printf("\nВыберите количество отправок (1 - 100, 2 - 500): ");
  std::cin >> choice;
  SEND_COUNT = (choice == 2) ? 500 : 100;

  printf("\nРазмер: %d Б, отправок: %d, payload: %d Б\n",
    BUFF_SIZE, SEND_COUNT, FRAG_PAYLOAD);

  switch (BUFF_SIZE) {
  case 1:
    BUFF_SIZE = 64;
  case 2:
    BUFF_SIZE = 4096;
  default:
  }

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
  
  LARGE_INTEGER start, end, freq;
  QueryPerformanceCounter(&start);
  QueryPerformanceFrequency(&freq);

  char data[4096];
  for (int i = 0; i < BUFF_SIZE; i++) data[i] = (char)('A' + (i % 26));

  for (int i = 0; i < SEND_COUNT; i++) {
    if (send_message(s, data, (uint32_t)i, BUFF_SIZE) != 0) {
      printf("Ошибка на отправке %d\n", i);
      break;
    }
  }

  char buff[1024];
  int n = recv(s, buff, sizeof(buff) - 1, 0);
  if (n == SOCKET_ERROR) {
    printf("recv failed (timeout?): %d\n", WSAGetLastError());
  }
  else {
    buff[n] = '\0';
    printf("Получено (%d байт): %s\n", n, buff);
  }

  QueryPerformanceCounter(&end);
  double time_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart;

  closesocket(s);
  WSACleanup();
  return 0;
}