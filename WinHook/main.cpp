#include <windows.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <fstream>

#pragma comment(lib, "user32.lib")

// --- Глобальные переменные ---
HHOOK g_hHook = NULL;
HWND g_hMainWnd = NULL;
std::vector<std::wstring> g_logBuffer;
int g_msgCount = 0;
int g_expectedMsgs = 500;
bool g_hookEnabled = true;

// Переменные для замеров
LARGE_INTEGER g_freq, g_startTime, g_endTime;
int g_targetMsgs = 0; // Сколько сообщений ждем для завершения замера

#define ID_BTN_START 101
#define ID_BTN_STOP  102
#define ID_BTN_LOG   103
#define ID_TIMER     201
#define ID_BTN_GEN   104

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
  OutputDebugStringW(ss.str().c_str());
}

LRESULT CALLBACK GetMsgProc(int code, WPARAM wParam, LPARAM lParam) {
  if (code == HC_ACTION && g_hookEnabled) {
    MSG* pMsg = (MSG*)lParam;
    if (pMsg->hwnd == g_hMainWnd) {
      // Если это наше сгенерированное сообщение
      if (pMsg->message == WM_USER + 1) {
        g_msgCount++;

        // Если достигли нужного количества - фиксируем конец замера
        if (g_targetMsgs > 0 && g_msgCount >= g_targetMsgs) {
          QueryPerformanceCounter(&g_endTime);
          double elapsed_ms = (double)(g_endTime.QuadPart - g_startTime.QuadPart) * 1000.0 / g_freq.QuadPart;

          std::wstringstream ss;
          ss << L"BENCHMARK_COMPLETE msgs=" << g_msgCount
            << L" time_ms=" << std::fixed << std::setprecision(3) << elapsed_ms;
          LogEvent(L"RESULT", ss.str());

          // Показываем результат в MessageBox (чтобы сразу видеть)
          std::wstringstream msgBox;
          msgBox << L"Обработано " << g_msgCount << L" сообщений.\n"
            << L"Время: " << std::fixed << std::setprecision(3) << elapsed_ms << L" мс";
          MessageBoxW(g_hMainWnd, msgBox.str().c_str(), L"Замер завершен", MB_OK | MB_ICONINFORMATION);

          g_targetMsgs = 0; // Сбрасываем
        }
      }
    }
  }
  return CallNextHookEx(g_hHook, code, wParam, lParam);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
  case WM_CREATE: {
    CreateWindowW(L"BUTTON", L"1. Установить перехват", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 10, 200, 30, hWnd, (HMENU)ID_BTN_START, NULL, NULL);
    CreateWindowW(L"BUTTON", L"2. Снять перехват", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 50, 200, 30, hWnd, (HMENU)ID_BTN_STOP, NULL, NULL);
    CreateWindowW(L"BUTTON", L"3. Генерация + Замер", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 90, 200, 30, hWnd, (HMENU)ID_BTN_GEN, NULL, NULL);
    CreateWindowW(L"BUTTON", L"4. Сохранить лог", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 130, 200, 30, hWnd, (HMENU)ID_BTN_LOG, NULL, NULL);

    SetTimer(hWnd, ID_TIMER, 1000, NULL);
    QueryPerformanceFrequency(&g_freq);
    LogEvent(L"APP_START", L"status=OK");
    break;
  }
  case WM_COMMAND: {
    switch (LOWORD(wParam)) {
    case ID_BTN_START:
      if (!g_hHook) {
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
        g_hookEnabled = false;
        UnhookWindowsHookEx(g_hHook);
        g_hHook = NULL;
        LogEvent(L"HOOK_REMOVE", L"status=OK");
      }
      break;
    case ID_BTN_GEN: {
      if (!g_hookEnabled || !g_hHook) {
        MessageBoxW(hWnd, L"Сначала установите перехват!", L"Ошибка", MB_ICONWARNING);
        break;
      }
      // Сбрасываем счетчики
      g_msgCount = 0;
      g_targetMsgs = g_expectedMsgs;

      LogEvent(L"GENERATE", L"start");
      QueryPerformanceCounter(&g_startTime); // СТАРТ ЗАМЕРА

      for (int i = 0; i < g_expectedMsgs; i++) {
        PostMessage(hWnd, WM_USER + 1, i, 0);
      }
      break;
    }
    case ID_BTN_LOG: {
      std::wofstream file("hook_log.txt");
      if (file.is_open()) {
        for (const auto& line : g_logBuffer) file << line << std::endl;
        file.close();
        MessageBoxW(hWnd, L"Лог сохранен в hook_log.txt", L"Успех", MB_OK);
      }
      break;
    }
    }
    break;
  }
  case WM_TIMER: {
    std::wstringstream ss;
    ss << L"Вариант 23. Перехвачено: " << g_msgCount << L" / " << g_expectedMsgs;
    SetWindowTextW(hWnd, ss.str().c_str());
    break;
  }
  case WM_DESTROY: {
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

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
  int argc;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (argc > 1) g_expectedMsgs = _wtoi(argv[1]);
  LocalFree(argv);

  const wchar_t CLASS_NAME[] = L"Lab06WinHookClass";
  WNDCLASSW wc = { 0 };
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = CLASS_NAME;
  wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  RegisterClassW(&wc);

  g_hMainWnd = CreateWindowExW(0, CLASS_NAME, L"Вариант 23. Замеры WH_GETMESSAGE",
    WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 600, 400,
    NULL, NULL, hInstance, NULL);
  if (!g_hMainWnd) return 0;

  ShowWindow(g_hMainWnd, nCmdShow);
  UpdateWindow(g_hMainWnd);

  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return 0;
}