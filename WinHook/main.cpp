#include <Windows.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <fstream>

#pragma comment(lib, "user32.lib")

// --- Глобальные переменные ---
HHOOK g_hHook = NULL;
HWND g_hMainWnd = NULL;
std::vector<std::wstring> g_logBuffer; // Буфер для лога
int g_msgCount = 0; // Счетчик перехваченных сообщений
int g_expectedMsgs = 500; // По умолчанию (из требований)
bool g_hookEnabled = true;

// Идентификаторы контролов
#define ID_BTN_START 101
#define ID_BTN_STOP  102
#define ID_BTN_LOG   103
#define ID_TIMER     201
#define ID_BTN_GEN   104

// --- Функция записи в лог ---
void LogEvent(const std::wstring& operation, const std::wstring& result) {
  SYSTEMTIME st;
  GetLocalTime(&st);

  std::wstringstream ss;
  ss << L"[" << std::setfill(L'0') << std::setw(2) << st.wHour << L":"
    << std::setfill(L'0') << std::setw(2) << st.wMinute << L":"
    << std::setfill(L'0') << std::setw(2) << st.wSecond << L"."
    << std::setfill(L'0') << std::setw(3) << st.wMilliseconds << L"] "
    << operation << L" " << result;

  g_logBuffer.push_back(ss.str());
  OutputDebugStringW(ss.str().c_str()); // Вывод в отладчик VS
}

// --- Перехватчик WH_GETMESSAGE ---
LRESULT CALLBACK GetMsgProc(int code, WPARAM wParam, LPARAM lParam) {
  if (code == HC_ACTION && g_hookEnabled) {
    MSG* pMsg = (MSG*)lParam;
    // Проверяем, что сообщение принадлежит нашему окну
    if (pMsg->hwnd == g_hMainWnd) {
      g_msgCount++;
      // Можно фильтровать по типу для подсчета категорий
      std::wstringstream ss;
      ss << L"MSG_CAPTURED type=" << pMsg->message;
      LogEvent(L"HOOK", ss.str());
    }
  }
  return CallNextHookEx(g_hHook, code, wParam, lParam);
}

// --- Оконная процедура ---
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
  case WM_CREATE: {
    // Создаем кнопки
    CreateWindowW(L"BUTTON", L"Установить перехват", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 10, 200, 30, hWnd, (HMENU)ID_BTN_START, NULL, NULL);

    CreateWindowW(L"BUTTON", L"Снять перехват", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 50, 200, 30, hWnd, (HMENU)ID_BTN_STOP, NULL, NULL);

    CreateWindowW(L"BUTTON", L"Сгенерировать PostMessage", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 90, 200, 30, hWnd, (HMENU)ID_BTN_GEN, NULL, NULL);

    CreateWindowW(L"BUTTON", L"Сохранить лог в файл", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 130, 200, 30, hWnd, (HMENU)ID_BTN_LOG, NULL, NULL);

    // Запускаем таймер (например, каждые 1000 мс)
    SetTimer(hWnd, ID_TIMER, 1000, NULL);

    LogEvent(L"APP_START", L"status=OK");
    break;
  }
  case WM_COMMAND: {
    switch (LOWORD(wParam)) {
    case ID_BTN_START:
      if (!g_hHook) {
        // Ставим хук на свой поток (GetCurrentThreadId)
        g_hHook = SetWindowsHookExW(WH_GETMESSAGE, GetMsgProc, NULL, GetCurrentThreadId());
        if (g_hHook) {
          g_hookEnabled = true;
          LogEvent(L"HOOK_INSTALL", L"status=OK");
        }
        else {
          LogEvent(L"HOOK_INSTALL", L"status=FAIL");
        }
      }
      break;

    case ID_BTN_STOP:
      if (g_hHook) {
        g_hookEnabled = false; // Отключаем запись
        UnhookWindowsHookEx(g_hHook);
        g_hHook = NULL;
        LogEvent(L"HOOK_REMOVE", L"status=OK");
      }
      break;

    case ID_BTN_GEN: {
      // Генерируем сообщения PostMessage для проверки
      LogEvent(L"GENERATE", L"start");
      for (int i = 0; i < g_expectedMsgs; i++) {
        PostMessage(hWnd, WM_USER + 1, i, 0);
      }
      LogEvent(L"GENERATE", L"end");
      break;
    }

    case ID_BTN_LOG: {
      // Сохранение лога в файл
      std::wofstream file("hook_log.txt");
      if (file.is_open()) {
        for (const auto& line : g_logBuffer) {
          file << line << std::endl;
        }
        file.close();
        MessageBoxW(hWnd, L"Лог сохранен в hook_log.txt", L"Успех", MB_OK);
      }
      break;
    }
    }
    break;
  }
  case WM_TIMER: {
    // Таймер для обновления заголовка окна (показывает счетчик)
    std::wstringstream ss;
    ss << L"Вариант 23. Перехвачено: " << g_msgCount;
    SetWindowTextW(hWnd, ss.str().c_str());
    break;
  }
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hWnd, &ps);
    // Здесь можно рисовать текст, если нужно
    EndPaint(hWnd, &ps);
    break;
  }
  case WM_DESTROY: {
    // Освобождение ресурсов
    if (g_hHook) UnhookWindowsHookEx(g_hHook);
    KillTimer(hWnd, ID_TIMER);
    LogEvent(L"APP_EXIT", L"status=OK");
    PostQuitMessage(0);
    break;
  }
  default:
    return DefWindowProcW(hWnd, msg, wParam, lParam);
  }
  return 0;
}

// --- Точка входа ---
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
  // 1. Парсим параметры командной строки (количество сообщений для генерации)
  int argc;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (argc > 1) {
    g_expectedMsgs = _wtoi(argv[1]);
  }
  LocalFree(argv);

  // 2. Регистрация класса окна
  const wchar_t CLASS_NAME[] = L"Lab06WinHookClass";
  WNDCLASSW wc = { 0 };
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = CLASS_NAME;
  wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClassW(&wc);

  // 3. Создание окна
  g_hMainWnd = CreateWindowExW(0, CLASS_NAME, L"Вариант 23. Перехват сообщений очереди",
    WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 600, 400,
    NULL, NULL, hInstance, NULL);
  if (!g_hMainWnd) return 0;

  ShowWindow(g_hMainWnd, nCmdShow);
  UpdateWindow(g_hMainWnd);

  // 4. Цикл сообщений
  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  return 0;
}