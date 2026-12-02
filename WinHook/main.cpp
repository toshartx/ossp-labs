#include <windows.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <iostream>

#pragma comment(lib, "user32.lib")

// --- Глобальные переменные ---
HHOOK g_hHook = NULL;
HWND g_hMainWnd = NULL;
HWND g_hEditLog = NULL; // Окно для вывода лога
std::vector<std::wstring> g_logBuffer;
int g_msgCount = 0;
int g_expectedMsgs = 500;
bool g_hookEnabled = true;

LARGE_INTEGER g_freq, g_startTime, g_endTime;
int g_targetMsgs = 0;
int g_runId = 1;

#define ID_BTN_START 101
#define ID_BTN_STOP  102
#define ID_BTN_LOG   103
#define ID_TIMER     201
#define ID_BTN_GEN   104
#define ID_BTN_GEN_NOMEASURE 105 // Новая кнопка

// --- Прототипы функций ---
void LogEvent(const std::wstring& operation, const std::wstring& result);
void SaveToCSV(int msgs, double time_ms);

// --- Реализация LogEvent ---
void LogEvent(const std::wstring& operation, const std::wstring& result) {
  SYSTEMTIME st;
  GetLocalTime(&st);
  std::wstringstream ss;
  ss << L"[" << std::setfill(L'0') << std::setw(2) << st.wHour << L":"
    << std::setfill(L'0') << std::setw(2) << st.wMinute << L":"
    << std::setfill(L'0') << std::setw(2) << st.wSecond << L"."
    << std::setfill(L'0') << std::setw(3) << st.wMilliseconds << L"] "
    << operation << L" " << result;

  // Сохраняем в буфер
  g_logBuffer.push_back(ss.str());

  // Дописываем в окно лога (если оно создано)
  if (g_hEditLog) {
    std::wstring text = ss.str() + L"\r\n";
    int len = GetWindowTextLengthW(g_hEditLog);
    SendMessageW(g_hEditLog, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(g_hEditLog, EM_REPLACESEL, FALSE, (LPARAM)text.c_str());
    // Автоскролл вниз
    SendMessageW(g_hEditLog, EM_SCROLLCARET, 0, 0);
  }

  OutputDebugStringW(ss.str().c_str());
}

// --- Реализация SaveToCSV ---
void SaveToCSV(int msgs, double time_ms) {
  const char* filename = "data\\results.csv"; // Путь в папку data
  bool fileExists = false;

  std::ifstream checkFile(filename);
  if (checkFile.good()) {
    fileExists = true;
  }
  checkFile.close();

  std::ofstream file(filename, std::ios::app);
  if (file.is_open()) {
    if (!fileExists) {
      file << "RunID,MsgCount,TimeMs\n";
    }
    file << g_runId << "," << msgs << ","
      << std::fixed << std::setprecision(3) << time_ms << "\n";
    file.close();

    std::wstringstream ss;
    ss << L"CSV_SAVED run=" << g_runId << L" msgs=" << msgs << L" time=" << time_ms;
    LogEvent(L"RESULT", ss.str());

    g_runId++;
  }
  else {
    LogEvent(L"ERROR", L"Не удалось открыть data\\results.csv для записи!");
    MessageBoxW(g_hMainWnd, L"Не удалось открыть data\\results.csv!\nУбедитесь, что папка data существует.", L"Ошибка", MB_ICONERROR);
  }
}

// --- Перехватчик ---
LRESULT CALLBACK GetMsgProc(int code, WPARAM wParam, LPARAM lParam) {
  if (code == HC_ACTION && g_hookEnabled) {
    MSG* pMsg = (MSG*)lParam;
    if (pMsg->hwnd == g_hMainWnd && pMsg->message == WM_USER + 1) {
      g_msgCount++;

      if (g_targetMsgs > 0 && g_msgCount >= g_targetMsgs) {
        QueryPerformanceCounter(&g_endTime);
        double elapsed_ms = (double)(g_endTime.QuadPart - g_startTime.QuadPart) * 1000.0 / g_freq.QuadPart;

        SaveToCSV(g_msgCount, elapsed_ms);

        std::wstringstream msgBox;
        msgBox << L"Обработано " << g_msgCount << L" сообщений.\n"
          << L"Время: " << std::fixed << std::setprecision(3) << elapsed_ms << L" мс\n\n"
          << L"Результат добавлен в data\\results.csv";
        MessageBoxW(g_hMainWnd, msgBox.str().c_str(), L"Замер завершен", MB_OK | MB_ICONINFORMATION);

        g_targetMsgs = 0;
      }
    }
  }
  return CallNextHookEx(g_hHook, code, wParam, lParam);
}

// --- Оконная процедура ---
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  switch (msg) {
  case WM_CREATE: {
    // Кнопки
    CreateWindowW(L"BUTTON", L"1. Установить перехват", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 10, 200, 30, hWnd, (HMENU)ID_BTN_START, NULL, NULL);
    CreateWindowW(L"BUTTON", L"2. Снять перехват", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 50, 200, 30, hWnd, (HMENU)ID_BTN_STOP, NULL, NULL);

    // Две кнопки генерации
    CreateWindowW(L"BUTTON", L"3a. Генерация (без замера)", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 90, 200, 30, hWnd, (HMENU)ID_BTN_GEN_NOMEASURE, NULL, NULL);
    CreateWindowW(L"BUTTON", L"3b. Генерация + Замер", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 130, 200, 30, hWnd, (HMENU)ID_BTN_GEN, NULL, NULL);

    CreateWindowW(L"BUTTON", L"4. Сохранить лог в файл", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
      10, 170, 200, 30, hWnd, (HMENU)ID_BTN_LOG, NULL, NULL);

    // Создаем многострочное текстовое поле для вывода лога
    g_hEditLog = CreateWindowW(L"EDIT", L"",
      WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
      220, 10, 350, 300, hWnd, NULL, NULL, NULL);

    // Чтение последнего RunID из файла
    std::ifstream inFile("data\\results.csv");
    if (inFile.good()) {
      std::string line;
      int lastRun = 0;
      while (std::getline(inFile, line)) {
        if (line.find("RunID") != std::string::npos) continue;
        size_t pos = line.find(',');
        if (pos != std::string::npos) {
          try {
            int id = std::stoi(line.substr(0, pos));
            if (id > lastRun) lastRun = id;
          }
          catch (...) {}
        }
      }
      g_runId = lastRun + 1;
    }
    inFile.close();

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

    case ID_BTN_GEN_NOMEASURE: { // Обычная генерация (без сохранения в CSV)
      if (!g_hookEnabled || !g_hHook) {
        MessageBoxW(hWnd, L"Сначала установите перехват!", L"Ошибка", MB_ICONWARNING);
        break;
      }
      g_msgCount = 0;
      g_targetMsgs = 0; // Отключаем замер

      LogEvent(L"GENERATE_NO_MEASURE", L"start");
      for (int i = 0; i < g_expectedMsgs; i++) {
        PostMessage(hWnd, WM_USER + 1, i, 0);
      }
      break;
    }

    case ID_BTN_GEN: { // Генерация с замером
      if (!g_hookEnabled || !g_hHook) {
        MessageBoxW(hWnd, L"Сначала установите перехват!", L"Ошибка", MB_ICONWARNING);
        break;
      }
      g_msgCount = 0;
      g_targetMsgs = g_expectedMsgs;

      LogEvent(L"GENERATE_AND_MEASURE", L"start");
      QueryPerformanceCounter(&g_startTime);

      for (int i = 0; i < g_expectedMsgs; i++) {
        PostMessage(hWnd, WM_USER + 1, i, 0);
      }
      break;
    }

    case ID_BTN_LOG: {
      std::wofstream file("logs\\hook_log.txt"); // Путь в папку logs
      if (file.is_open()) {
        for (const auto& line : g_logBuffer) file << line << std::endl;
        file.close();
        MessageBoxW(hWnd, L"Лог сохранен в logs\\hook_log.txt", L"Успех", MB_OK);
      }
      else {
        MessageBoxW(hWnd, L"Не удалось открыть logs\\hook_log.txt!\nУбедитесь, что папка logs существует.", L"Ошибка", MB_ICONERROR);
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
  case WM_SIZE: { // Растягивание поля лога при изменении размера окна
    if (g_hEditLog) {
      RECT rc;
      GetClientRect(hWnd, &rc);
      SetWindowPos(g_hEditLog, NULL, 220, 10, rc.right - 230, rc.bottom - 20, SWP_NOZORDER);
    }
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

// --- Точка входа ---
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
  int argc;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (argc > 1) {
    g_expectedMsgs = _wtoi(argv[1]);
  }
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
    WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 800, 400, // Чуть шире, чтобы влез лог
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