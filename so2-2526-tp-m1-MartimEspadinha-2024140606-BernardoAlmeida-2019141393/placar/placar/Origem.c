#include <windows.h>
#include <tchar.h>
#include <io.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define TAM 200
#define REG_KEY     _T("Software\\TrabSO2")
#define REG_NPIPE   _T("NPIPE")
#define EVENT_NOTIF _T("notificar")

typedef struct {
    BYTE  tipo;
    TCHAR msg[140];
    DWORD duracao;
} MSG_ALERTA;

typedef struct {
    TCHAR  pipeName[TAM];
    BOOL   continua;
    HANDLE hStopEvent;
} ControlData;

DWORD WINAPI AlertThread(LPVOID lpParam) {
    ControlData* pcd = (ControlData*)lpParam;
    HANDLE hNotifica, hTimer;
    HANDLE waitHandles[2], timerHandles[3];
    LARGE_INTEGER liDueTime;
    HKEY hKey;
    MSG_ALERTA alerta;
    DWORD tamanho, ret, retTimer;
    SYSTEMTIME st;

    hNotifica = CreateEvent(NULL, TRUE, FALSE, EVENT_NOTIF);
    if (hNotifica == NULL) {
        _tprintf(_T("Erro ao abrir evento notificar (%d).\n"), GetLastError());
        return 1;
    }

    hTimer = CreateWaitableTimer(NULL, TRUE, NULL);
    if (hTimer == NULL) {
        _tprintf(_T("Erro ao criar waitable timer (%d).\n"), GetLastError());
        CloseHandle(hNotifica);
        return 1;
    }

    waitHandles[0] = hNotifica;
    waitHandles[1] = pcd->hStopEvent;

    timerHandles[0] = hTimer;
    timerHandles[1] = pcd->hStopEvent;
    timerHandles[2] = hNotifica;

    while (1) {
        ret = WaitForMultipleObjects(2, waitHandles, FALSE, INFINITE);

        if (ret == WAIT_OBJECT_0 + 1) break;  // paragem
        if (ret != WAIT_OBJECT_0) break;       // erro

        retTimer = WAIT_OBJECT_0 + 2;
        while (retTimer == WAIT_OBJECT_0 + 2) {

            if (RegOpenKeyEx(HKEY_CURRENT_USER, REG_KEY, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
                _tprintf(_T("\nAviso: nao foi possivel abrir a chave do Registry.\n"));
                ResetEvent(hNotifica);
                break;
            }

            tamanho = sizeof(MSG_ALERTA);
            DWORD tipoReg;
            if (RegQueryValueEx(hKey, pcd->pipeName, NULL, &tipoReg, (LPBYTE)&alerta, &tamanho) != ERROR_SUCCESS
                || tipoReg != REG_BINARY) {
                _tprintf(_T("\nAviso: nao foi possivel ler o alerta do Registry (ou tipo invalido).\n"));
                ResetEvent(hNotifica);
                RegCloseKey(hKey);
                break;
            }

            GetLocalTime(&st);
            _tprintf(_T("\n%02d/%02d/%04d (%02d:%02d:%02d): '%s' (%d segundos)\nCMD> "),
                st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute, st.wSecond,
                alerta.msg, alerta.duracao);

            ResetEvent(hNotifica);
            RegCloseKey(hKey);

            liDueTime.QuadPart = -(LONGLONG)alerta.duracao * 10000000LL;
            SetWaitableTimer(hTimer, &liDueTime, 0, NULL, NULL, FALSE);

            retTimer = WaitForMultipleObjects(3, timerHandles, FALSE, INFINITE);

            if (retTimer == WAIT_OBJECT_0 + 1) { 
                CancelWaitableTimer(hTimer);
                CloseHandle(hTimer);
                CloseHandle(hNotifica);
                return 0;
            }

            if (retTimer == WAIT_OBJECT_0 + 2) {
                CancelWaitableTimer(hTimer); 
            }
            else {
                // timer expirou normalmente
                GetLocalTime(&st);
                _tprintf(_T("\n%02d/%02d/%04d (%02d:%02d:%02d): '---'\nCMD> "),
                    st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute, st.wSecond);
            }
        }
    }

    CancelWaitableTimer(hTimer);
    CloseHandle(hTimer);
    CloseHandle(hNotifica);
    return 0;
}

int _tmain(int argc, TCHAR* argv[]) {
    ControlData cdata;
    HANDLE hAlertThread;
    TCHAR cmd[TAM], existingVal[TAM];
    HKEY hKey;
    DWORD tamanho;
    BOOL ligado = FALSE;
    int id;

#ifdef UNICODE
    _setmode(_fileno(stdin), _O_WTEXT);
    _setmode(_fileno(stdout), _O_WTEXT);
    _setmode(_fileno(stderr), _O_WTEXT);
#endif

    cdata.continua = TRUE;
    srand((unsigned)time(NULL));

    if (argc >= 2) {
        _tcscpy_s(cdata.pipeName, TAM, argv[1]);
    }
    else {
        if (RegOpenKeyEx(HKEY_CURRENT_USER, REG_KEY, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            tamanho = TAM * sizeof(TCHAR);
            if (RegQueryValueEx(hKey, REG_NPIPE, NULL, NULL, (LPBYTE)cdata.pipeName, &tamanho) != ERROR_SUCCESS) {
                _tprintf(_T("[ERRO] O nome do 'NPIPE' nao foi especificado (args ou registry)!\n"));
                RegCloseKey(hKey);
                return 1;
            }
            RegCloseKey(hKey);
        }
        else {
            _tprintf(_T("[ERRO] O nome do 'NPIPE' nao foi especificado (args ou registry)!\n"));
            return 1;
        }
    }

    if (RegCreateKeyEx(HKEY_CURRENT_USER, REG_KEY, 0, NULL, REG_OPTION_NON_VOLATILE,
        KEY_ALL_ACCESS, NULL, &hKey, NULL) == ERROR_SUCCESS) {
        tamanho = TAM * sizeof(TCHAR);
        if (RegQueryValueEx(hKey, REG_NPIPE, NULL, NULL, (LPBYTE)existingVal, &tamanho) != ERROR_SUCCESS)
            RegSetValueEx(hKey, REG_NPIPE, 0, REG_SZ, (LPBYTE)cdata.pipeName,
                (_tcslen(cdata.pipeName) + 1) * sizeof(TCHAR));
        RegCloseKey(hKey);
    }

    _tprintf(_T("Named Pipe = '%s'\n"), cdata.pipeName);

    cdata.hStopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (cdata.hStopEvent == NULL) {
        _tprintf(_T("Erro ao criar evento de paragem (%d).\n"), GetLastError());
        return 1;
    }

    hAlertThread = CreateThread(NULL, 0, AlertThread, &cdata, 0, NULL);
    if (hAlertThread == NULL) {
        _tprintf(_T("Erro ao criar thread de alertas (%d).\n"), GetLastError());
        CloseHandle(cdata.hStopEvent);
        return 1;
    }

    while (cdata.continua) {
        _tprintf(_T("CMD> "));
        _tscanf_s(_T("%s"), cmd, TAM);

        if (_tcsicmp(cmd, _T("liga")) == 0) {
            if (ligado) {
                _tprintf(_T("Placar ja esta ligado. Identificador = %d\n"), id);
            }
            else {
                id = (rand() % 99) + 1;
                ligado = TRUE;
                _tprintf(_T("Identificador = %d\n"), id);
            }
        }
        else if (_tcsicmp(cmd, _T("desliga")) == 0) {
            _tprintf(_T("A terminar...\n"));
            cdata.continua = FALSE;
            SetEvent(cdata.hStopEvent);
            break;
        }
        else {
            _tprintf(_T("Comando desconhecido: '%s'\n"), cmd);
        }
    }

    WaitForSingleObject(hAlertThread, INFINITE);
    CloseHandle(hAlertThread);
    CloseHandle(cdata.hStopEvent);

    return 0;
}