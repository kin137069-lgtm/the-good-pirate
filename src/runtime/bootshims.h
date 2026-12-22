/* AC4 iOS native port - boot shims (phase 5): USER32/ADVAPI32/Uplay
 * offline/GFSDK/D3D11+DXGI logging stubs/Steam offline/Bink/WS2 offline.
 * gen_imports.py wires imports whose name matches ac4_boot_<Name> here
 * (ordinals: ac4_boot_<DLL>_<OrdinalN>; GFSDK mangled names map to
 * ac4_boot_GFSDK_Generic). Stdcall unless noted cdecl (Uplay/Steam/GFSDK). */
#ifndef AC4_BOOTSHIMS_H
#define AC4_BOOTSHIMS_H
#include "cpu.h"
#include "kernel32.h" /* round22 Ac4Win22Stats */
void ac4_boot_win22_stats(Ac4Win22Stats*out);
void ac4_boot_GFSDK_Generic(Cpu*c);
/* Round24 named GFSDK entry points (was one indistinguishable
 * generic for all 17 mangled imports: out-params never written). */
void ac4_boot_GFSDK_SSAO_Initialize(Cpu*c);
void ac4_boot_GFSDK_SSAO_SetInputDepths(Cpu*c);
void ac4_boot_GFSDK_SSAO_ReleaseResources(Cpu*c);
void ac4_boot_GFSDK_SSAO_RenderAO(Cpu*c);
void ac4_boot_GFSDK_SSAO_SetParameters(Cpu*c);
void ac4_boot_GFSDK_SSAO_SetInputNormals(Cpu*c);
void ac4_boot_GFSDK_Shadow_AddBuffer(Cpu*c);
void ac4_boot_GFSDK_Shadow_OpenDX(Cpu*c);
void ac4_boot_GFSDK_Shadow_CloseDX(Cpu*c);
void ac4_boot_GFSDK_Shadow_FinalizeBuffer(Cpu*c);
void ac4_boot_GFSDK_Shadow_RenderExternal(Cpu*c);
void ac4_boot_GFSDK_Shadow_ClearBuffer(Cpu*c);
void ac4_boot_GFSDK_Shadow_RemoveBuffer(Cpu*c);
void ac4_boot_GFSDK_Godrays_RenderVolume(Cpu*c);
void ac4_boot_GFSDK_Godrays_GetVersion(Cpu*c);
void ac4_boot_GFSDK_Godrays_OpenDX(Cpu*c);
void ac4_boot_GFSDK_Godrays_CloseDX(Cpu*c);
/* Phase85: preset render scale -> reported display size.
 * AC4_RENDER_SCALE_PCT (Low=60) scales 1920x1080 down (even,
 * min 960x540); unset/100 = exact prior 1920x1080. Guest then
 * creates swapchain/RTs at the lower size natively. */
uint32_t ac4_display_w(void); uint32_t ac4_display_h(void);
void ac4_audio_census_dump(void); /* phase 31: XAudio2/Bink counters to stderr */
void ac4_watch36_input_dump(const char*tag); /* phase 36: inject delivery proof */
uint32_t ac4_fake_com(Cpu*c,const char*name); /* guest COM object, logged vtable */
void ac4_boot_WS2_32_Ordinal7(Cpu*c); /* WS2_32.dll!Ordinal7 */
void ac4_boot_WS2_32_Ordinal23(Cpu*c); /* WS2_32.dll!Ordinal23 */
void ac4_boot_WS2_32_Ordinal6(Cpu*c); /* WS2_32.dll!Ordinal6 */
void ac4_boot_WS2_32_Ordinal2(Cpu*c); /* WS2_32.dll!Ordinal2 */
void ac4_boot_WS2_32_Ordinal4(Cpu*c); /* WS2_32.dll!Ordinal4 */
void ac4_boot_WS2_32_Ordinal19(Cpu*c); /* WS2_32.dll!Ordinal19 */
void ac4_boot_WS2_32_Ordinal16(Cpu*c); /* WS2_32.dll!Ordinal16 */
void ac4_boot_WS2_32_Ordinal21(Cpu*c); /* WS2_32.dll!Ordinal21 */
void ac4_boot_WS2_32_Ordinal10(Cpu*c); /* WS2_32.dll!Ordinal10 */
void ac4_boot_WS2_32_Ordinal3(Cpu*c); /* WS2_32.dll!Ordinal3 */
void ac4_boot_WS2_32_Ordinal1(Cpu*c); /* WS2_32.dll!Ordinal1 */
void ac4_boot_WS2_32_Ordinal13(Cpu*c); /* WS2_32.dll!Ordinal13 */
void ac4_boot_WS2_32_Ordinal20(Cpu*c); /* WS2_32.dll!Ordinal20 */
void ac4_boot_WS2_32_Ordinal17(Cpu*c); /* WS2_32.dll!Ordinal17 */
void ac4_boot_WS2_32_Ordinal12(Cpu*c); /* WS2_32.dll!Ordinal12 */
void ac4_boot_getnameinfo(Cpu*c); /* WS2_32.dll!getnameinfo */
void ac4_boot_WS2_32_Ordinal52(Cpu*c); /* WS2_32.dll!Ordinal52 */
void ac4_boot_WS2_32_Ordinal57(Cpu*c); /* WS2_32.dll!Ordinal57 */
void ac4_boot_WS2_32_Ordinal14(Cpu*c); /* WS2_32.dll!Ordinal14 */
void ac4_boot_WS2_32_Ordinal15(Cpu*c); /* WS2_32.dll!Ordinal15 */
void ac4_boot_WS2_32_Ordinal11(Cpu*c); /* WS2_32.dll!Ordinal11 */
void ac4_boot_WS2_32_Ordinal9(Cpu*c); /* WS2_32.dll!Ordinal9 */
void ac4_boot_WS2_32_Ordinal8(Cpu*c); /* WS2_32.dll!Ordinal8 */
void ac4_boot_WS2_32_Ordinal115(Cpu*c); /* WS2_32.dll!Ordinal115 */
void ac4_boot_WS2_32_Ordinal151(Cpu*c); /* WS2_32.dll!Ordinal151 */
void ac4_boot_WS2_32_Ordinal116(Cpu*c); /* WS2_32.dll!Ordinal116 */
void ac4_boot_WS2_32_Ordinal18(Cpu*c); /* WS2_32.dll!Ordinal18 */
void ac4_boot_WS2_32_Ordinal111(Cpu*c); /* WS2_32.dll!Ordinal111 */
void ac4_boot_WSAIoctl(Cpu*c); /* WS2_32.dll!WSAIoctl */
void ac4_boot_WSAGetOverlappedResult(Cpu*c); /* WS2_32.dll!WSAGetOverlappedResult */
void ac4_boot_WSAWaitForMultipleEvents(Cpu*c); /* WS2_32.dll!WSAWaitForMultipleEvents */
void ac4_boot_WSASocketA(Cpu*c); /* WS2_32.dll!WSASocketA */
void ac4_boot_WSASendTo(Cpu*c); /* WS2_32.dll!WSASendTo */
void ac4_boot_WSAResetEvent(Cpu*c); /* WS2_32.dll!WSAResetEvent */
void ac4_boot_WSARecvFrom(Cpu*c); /* WS2_32.dll!WSARecvFrom */
void ac4_boot_WSACreateEvent(Cpu*c); /* WS2_32.dll!WSACreateEvent */
void ac4_boot_WSACloseEvent(Cpu*c); /* WS2_32.dll!WSACloseEvent */
void ac4_boot_freeaddrinfo(Cpu*c); /* WS2_32.dll!freeaddrinfo */
void ac4_boot_getaddrinfo(Cpu*c); /* WS2_32.dll!getaddrinfo */
void ac4_boot_Direct3DCreate9(Cpu*c); /* d3d9.dll!Direct3DCreate9 */
void ac4_boot_wglMakeCurrent(Cpu*c); /* OPENGL32.dll!wglMakeCurrent */
void ac4_boot_wglCreateContext(Cpu*c); /* OPENGL32.dll!wglCreateContext */
void ac4_boot_wglDeleteContext(Cpu*c); /* OPENGL32.dll!wglDeleteContext */
void ac4_boot_glGetString(Cpu*c); /* OPENGL32.dll!glGetString */
void ac4_boot_D3DCompile(Cpu*c); /* D3DCOMPILER_43.dll!D3DCompile */
void ac4_boot_D3D11CreateDevice(Cpu*c); /* d3d11.dll!D3D11CreateDevice */
void ac4_boot_D3DX11CreateTextureFromFileA(Cpu*c); /* d3dx11_43.dll!D3DX11CreateTextureFromFileA */
void ac4_boot_CreateDXGIFactory1(Cpu*c); /* dxgi.dll!CreateDXGIFactory1 */
void ac4_boot_GFSDK_MultiRes_CreateClassInterface(Cpu*c); /* GFSDK_MultiRes.win32.dll!GFSDK_MultiRes_CreateClassInterface */
void ac4_boot_GFSDK_PSM_Create(Cpu*c); /* GFSDK_PSM.win32.dll!GFSDK_PSM_Create */
void ac4_boot_GFSDK_GSA_GetResolution(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_GetResolution */
void ac4_boot_GFSDK_GSA_InitializeSDK(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_InitializeSDK */
void ac4_boot_GFSDK_GSA_RegisterOption(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_RegisterOption */
void ac4_boot_GFSDK_GSA_RegisterResolutions(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_RegisterResolutions */
void ac4_boot_GFSDK_GSA_LoadConfigFile(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_LoadConfigFile */
void ac4_boot_GFSDK_GSA_ReleaseSDK(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_ReleaseSDK */
void ac4_boot_GFSDK_GSA_SetOptionValue(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_SetOptionValue */
void ac4_boot_GFSDK_GSA_SetResolution(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_SetResolution */
void ac4_boot_GFSDK_GSA_SaveConfigFile(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_SaveConfigFile */
void ac4_boot_GFSDK_GSA_GetOptionValue(Cpu*c); /* GFSDK_GSA.win32.dll!GFSDK_GSA_GetOptionValue */
void ac4_boot_XINPUT1_3_Ordinal3(Cpu*c); /* XINPUT1_3.dll!Ordinal3 */
void ac4_boot_XINPUT1_3_Ordinal2(Cpu*c); /* XINPUT1_3.dll!Ordinal2 */
void ac4_boot_XINPUT1_3_Ordinal4(Cpu*c); /* XINPUT1_3.dll!Ordinal4 */
void ac4_boot_DirectInput8Create(Cpu*c); /* DINPUT8.dll!DirectInput8Create */
void ac4_boot_BinkSetSpeakerVolumes(Cpu*c); /* bink2w32.dll!_BinkSetSpeakerVolumes@20 */
void ac4_boot_BinkOpenXAudio2(Cpu*c); /* bink2w32.dll!_BinkOpenXAudio2@4 */
void ac4_boot_BinkSetSoundSystem(Cpu*c); /* bink2w32.dll!_BinkSetSoundSystem@8 */
void ac4_boot_BinkWait(Cpu*c); /* bink2w32.dll!_BinkWait@4 */
void ac4_boot_BinkDoFrame(Cpu*c); /* bink2w32.dll!_BinkDoFrame@4 */
void ac4_boot_BinkShouldSkip(Cpu*c); /* bink2w32.dll!_BinkShouldSkip@4 */
void ac4_boot_BinkRegisterFrameBuffers(Cpu*c); /* bink2w32.dll!_BinkRegisterFrameBuffers@8 */
void ac4_boot_BinkSetSoundTrack(Cpu*c); /* bink2w32.dll!_BinkSetSoundTrack@8 */
void ac4_boot_BinkOpen(Cpu*c); /* bink2w32.dll!_BinkOpen@8 */
void ac4_boot_BinkSetMemory(Cpu*c); /* bink2w32.dll!_BinkSetMemory@8 */
void ac4_boot_BinkSetVolume(Cpu*c); /* bink2w32.dll!_BinkSetVolume@12 */
void ac4_boot_BinkClose(Cpu*c); /* bink2w32.dll!_BinkClose@4 */
void ac4_boot_BinkSetIO(Cpu*c); /* bink2w32.dll!_BinkSetIO@4 */
void ac4_boot_BinkPause(Cpu*c); /* bink2w32.dll!_BinkPause@8 */
void ac4_boot_BinkGoto(Cpu*c); /* bink2w32.dll!_BinkGoto@12 */
void ac4_boot_BinkNextFrame(Cpu*c); /* bink2w32.dll!_BinkNextFrame@4 */
void ac4_boot_BinkGetFrameBuffersInfo(Cpu*c); /* bink2w32.dll!_BinkGetFrameBuffersInfo@8 */
void ac4_boot_GetAdaptersAddresses(Cpu*c); /* IPHLPAPI.DLL!GetAdaptersAddresses */
void ac4_boot_GetIfEntry(Cpu*c); /* IPHLPAPI.DLL!GetIfEntry */
void ac4_boot_GetBestInterface(Cpu*c); /* IPHLPAPI.DLL!GetBestInterface */
void ac4_boot_UPLAY_ACH_GetAchievements(Cpu*c); /* uplay_r1_loader.dll!UPLAY_ACH_GetAchievements */
void ac4_boot_UPLAY_ACH_EarnAchievement(Cpu*c); /* uplay_r1_loader.dll!UPLAY_ACH_EarnAchievement */
void ac4_boot_UPLAY_GetOverlappedOperationResult(Cpu*c); /* uplay_r1_loader.dll!UPLAY_GetOverlappedOperationResult */
void ac4_boot_UPLAY_SAVE_Remove(Cpu*c); /* uplay_r1_loader.dll!UPLAY_SAVE_Remove */
void ac4_boot_UPLAY_USER_GetEmailUtf8(Cpu*c); /* uplay_r1_loader.dll!UPLAY_USER_GetEmailUtf8 */
void ac4_boot_UPLAY_USER_GetPasswordUtf8(Cpu*c); /* uplay_r1_loader.dll!UPLAY_USER_GetPasswordUtf8 */
void ac4_boot_UPLAY_OVERLAY_SetShopUrl(Cpu*c); /* uplay_r1_loader.dll!UPLAY_OVERLAY_SetShopUrl */
void ac4_boot_UPLAY_USER_IsOwned(Cpu*c); /* uplay_r1_loader.dll!UPLAY_USER_IsOwned */
void ac4_boot_UPLAY_OVERLAY_Show(Cpu*c); /* uplay_r1_loader.dll!UPLAY_OVERLAY_Show */
void ac4_boot_UPLAY_HasOverlappedOperationCompleted(Cpu*c); /* uplay_r1_loader.dll!UPLAY_HasOverlappedOperationCompleted */
void ac4_boot_UPLAY_GetLastError(Cpu*c); /* uplay_r1_loader.dll!UPLAY_GetLastError */
void ac4_boot_UPLAY_Update(Cpu*c); /* uplay_r1_loader.dll!UPLAY_Update */
void ac4_boot_UPLAY_USER_GetUsernameUtf8(Cpu*c); /* uplay_r1_loader.dll!UPLAY_USER_GetUsernameUtf8 */
void ac4_boot_UPLAY_SAVE_Close(Cpu*c); /* uplay_r1_loader.dll!UPLAY_SAVE_Close */
void ac4_boot_UPLAY_SAVE_SetName(Cpu*c); /* uplay_r1_loader.dll!UPLAY_SAVE_SetName */
void ac4_boot_UPLAY_SAVE_Write(Cpu*c); /* uplay_r1_loader.dll!UPLAY_SAVE_Write */
void ac4_boot_UPLAY_SAVE_Open(Cpu*c); /* uplay_r1_loader.dll!UPLAY_SAVE_Open */
void ac4_boot_UPLAY_SAVE_Read(Cpu*c); /* uplay_r1_loader.dll!UPLAY_SAVE_Read */
void ac4_boot_UPLAY_Release(Cpu*c); /* uplay_r1_loader.dll!UPLAY_Release */
void ac4_boot_UPLAY_USER_GetCdKeys(Cpu*c); /* uplay_r1_loader.dll!UPLAY_USER_GetCdKeys */
void ac4_boot_UPLAY_GetNextEvent(Cpu*c); /* uplay_r1_loader.dll!UPLAY_GetNextEvent */
void ac4_boot_UPLAY_Quit(Cpu*c); /* uplay_r1_loader.dll!UPLAY_Quit */
void ac4_boot_UPLAY_SAVE_GetSavegames(Cpu*c); /* uplay_r1_loader.dll!UPLAY_SAVE_GetSavegames */
void ac4_boot_UPLAY_Startup(Cpu*c); /* uplay_r1_loader.dll!UPLAY_Startup */
void ac4_boot_SystemParametersInfoA(Cpu*c); /* USER32.dll!SystemParametersInfoA */
void ac4_boot_ShowWindow(Cpu*c); /* USER32.dll!ShowWindow */
void ac4_boot_DefWindowProcA(Cpu*c); /* USER32.dll!DefWindowProcA */
void ac4_boot_DestroyWindow(Cpu*c); /* USER32.dll!DestroyWindow */
void ac4_boot_GetDC(Cpu*c); /* USER32.dll!GetDC */
void ac4_boot_UpdateWindow(Cpu*c); /* USER32.dll!UpdateWindow */
void ac4_boot_CreateWindowExA(Cpu*c); /* USER32.dll!CreateWindowExA */
void ac4_boot_AdjustWindowRect(Cpu*c); /* USER32.dll!AdjustWindowRect */
void ac4_boot_RegisterClassExA(Cpu*c); /* USER32.dll!RegisterClassExA */
void ac4_boot_LoadIconA(Cpu*c); /* USER32.dll!LoadIconA */
void ac4_boot_LoadCursorA(Cpu*c); /* USER32.dll!LoadCursorA */
void ac4_boot_LoadImageA(Cpu*c); /* USER32.dll!LoadImageA */
void ac4_boot_TranslateMessage(Cpu*c); /* USER32.dll!TranslateMessage */
void ac4_boot_DispatchMessageA(Cpu*c); /* USER32.dll!DispatchMessageA */
void ac4_boot_PeekMessageA(Cpu*c); /* USER32.dll!PeekMessageA */
void ac4_boot_GetAsyncKeyState(Cpu*c); /* USER32.dll!GetAsyncKeyState */
void ac4_boot_PostQuitMessage(Cpu*c); /* USER32.dll!PostQuitMessage */
void ac4_boot_UnregisterDeviceNotification(Cpu*c); /* USER32.dll!UnregisterDeviceNotification */
void ac4_boot_RegisterDeviceNotificationA(Cpu*c); /* USER32.dll!RegisterDeviceNotificationA */
void ac4_boot_IsIconic(Cpu*c); /* USER32.dll!IsIconic */
void ac4_boot_MessageBoxW(Cpu*c); /* USER32.dll!MessageBoxW */
void ac4_boot_GetWindowRect(Cpu*c); /* USER32.dll!GetWindowRect */
void ac4_boot_GetDesktopWindow(Cpu*c); /* USER32.dll!GetDesktopWindow */
void ac4_boot_RegisterClassA(Cpu*c); /* USER32.dll!RegisterClassA */
void ac4_boot_UnregisterClassA(Cpu*c); /* USER32.dll!UnregisterClassA */
void ac4_boot_ReleaseDC(Cpu*c); /* USER32.dll!ReleaseDC */
void ac4_boot_PostMessageA(Cpu*c); /* USER32.dll!PostMessageA */
void ac4_boot_EnumDisplayDevicesA(Cpu*c); /* USER32.dll!EnumDisplayDevicesA */
void ac4_boot_GetMonitorInfoA(Cpu*c); /* USER32.dll!GetMonitorInfoA */
void ac4_boot_MonitorFromWindow(Cpu*c); /* USER32.dll!MonitorFromWindow */
void ac4_boot_GetActiveWindow(Cpu*c); /* USER32.dll!GetActiveWindow */
void ac4_boot_MessageBoxA(Cpu*c); /* USER32.dll!MessageBoxA */
void ac4_boot_GetWindowPlacement(Cpu*c); /* USER32.dll!GetWindowPlacement */
void ac4_boot_IsWindowVisible(Cpu*c); /* USER32.dll!IsWindowVisible */
void ac4_boot_IsWindow(Cpu*c); /* USER32.dll!IsWindow */
void ac4_boot_GetRawInputDeviceInfoA(Cpu*c); /* USER32.dll!GetRawInputDeviceInfoA */
void ac4_boot_GetRawInputDeviceList(Cpu*c); /* USER32.dll!GetRawInputDeviceList */
void ac4_boot_GetForegroundWindow(Cpu*c); /* USER32.dll!GetForegroundWindow */
void ac4_boot_CallWindowProcW(Cpu*c); /* USER32.dll!CallWindowProcW */
void ac4_boot_SetWindowLongW(Cpu*c); /* USER32.dll!SetWindowLongW */
void ac4_boot_GetWindowLongW(Cpu*c); /* USER32.dll!GetWindowLongW */
void ac4_boot_RegisterDeviceNotificationW(Cpu*c); /* USER32.dll!RegisterDeviceNotificationW */
void ac4_boot_GetUserObjectInformationW(Cpu*c); /* USER32.dll!GetUserObjectInformationW */
void ac4_boot_GetProcessWindowStation(Cpu*c); /* USER32.dll!GetProcessWindowStation */
void ac4_boot_GetClientRect(Cpu*c); /* USER32.dll!GetClientRect */
void ac4_boot_ShowCursor(Cpu*c); /* USER32.dll!ShowCursor */
void ac4_boot_GetSystemMetrics(Cpu*c); /* USER32.dll!GetSystemMetrics */
void ac4_boot_SetPixelFormat(Cpu*c); /* GDI32.dll!SetPixelFormat */
void ac4_boot_CreateDCA(Cpu*c); /* GDI32.dll!CreateDCA */
void ac4_boot_ExtEscape(Cpu*c); /* GDI32.dll!ExtEscape */
void ac4_boot_DeleteDC(Cpu*c); /* GDI32.dll!DeleteDC */
void ac4_boot_ChoosePixelFormat(Cpu*c); /* GDI32.dll!ChoosePixelFormat */
void ac4_boot_RegOpenKeyExA(Cpu*c); /* ADVAPI32.dll!RegOpenKeyExA */
void ac4_boot_RegQueryValueExA(Cpu*c); /* ADVAPI32.dll!RegQueryValueExA */
void ac4_boot_RegisterEventSourceA(Cpu*c); /* ADVAPI32.dll!RegisterEventSourceA */
void ac4_boot_RegSetValueExA(Cpu*c); /* ADVAPI32.dll!RegSetValueExA */
void ac4_boot_RegCreateKeyExA(Cpu*c); /* ADVAPI32.dll!RegCreateKeyExA */
void ac4_boot_DeregisterEventSource(Cpu*c); /* ADVAPI32.dll!DeregisterEventSource */
void ac4_boot_ReportEventA(Cpu*c); /* ADVAPI32.dll!ReportEventA */
void ac4_boot_RegCloseKey(Cpu*c); /* ADVAPI32.dll!RegCloseKey */
void ac4_boot_SHCreateDirectoryExW(Cpu*c); /* SHELL32.dll!SHCreateDirectoryExW */
void ac4_boot_SHGetSpecialFolderPathW(Cpu*c); /* SHELL32.dll!SHGetSpecialFolderPathW */
void ac4_boot_ShellExecuteA(Cpu*c); /* SHELL32.dll!ShellExecuteA */
void ac4_boot_CoCreateInstance(Cpu*c); /* ole32.dll!CoCreateInstance */
void ac4_boot_CoInitializeEx(Cpu*c); /* ole32.dll!CoInitializeEx */
void ac4_boot_CoInitialize(Cpu*c); /* ole32.dll!CoInitialize */
void ac4_boot_CoUninitialize(Cpu*c); /* ole32.dll!CoUninitialize */
void ac4_boot_CoSetProxyBlanket(Cpu*c); /* ole32.dll!CoSetProxyBlanket */
void ac4_boot_OLEAUT32_Ordinal2(Cpu*c); /* OLEAUT32.dll!Ordinal2 */
void ac4_boot_OLEAUT32_Ordinal6(Cpu*c); /* OLEAUT32.dll!Ordinal6 */
void ac4_boot_OLEAUT32_Ordinal9(Cpu*c); /* OLEAUT32.dll!Ordinal9 */
void ac4_boot_OLEAUT32_Ordinal8(Cpu*c); /* OLEAUT32.dll!Ordinal8 */
void ac4_boot_GetFileVersionInfoA(Cpu*c); /* VERSION.dll!GetFileVersionInfoA */
void ac4_boot_GetFileVersionInfoSizeA(Cpu*c); /* VERSION.dll!GetFileVersionInfoSizeA */
void ac4_boot_VerQueryValueA(Cpu*c); /* VERSION.dll!VerQueryValueA */
void ac4_boot_WSOCK32_Ordinal22(Cpu*c); /* WSOCK32.dll!Ordinal22 */
void ac4_boot_WSOCK32_Ordinal101(Cpu*c); /* WSOCK32.dll!Ordinal101 */
void ac4_boot_WSOCK32_Ordinal5(Cpu*c); /* WSOCK32.dll!Ordinal5 */
void ac4_boot_WSOCK32_Ordinal112(Cpu*c); /* WSOCK32.dll!Ordinal112 */
void ac4_boot_timeGetTime(Cpu*c); /* WINMM.dll!timeGetTime */
void ac4_boot_InternetSetCookieExA(Cpu*c); /* WININET.dll!InternetSetCookieExA */
void ac4_boot_SteamAPI_Shutdown(Cpu*c); /* steam_api.dll!SteamAPI_Shutdown */
void ac4_boot_SteamUserStats(Cpu*c); /* steam_api.dll!SteamUserStats */
void ac4_boot_SteamAPI_Init(Cpu*c); /* steam_api.dll!SteamAPI_Init */
void ac4_boot_SteamAPI_RestartAppIfNecessary(Cpu*c); /* steam_api.dll!SteamAPI_RestartAppIfNecessary */
void ac4_boot_SteamUtils(Cpu*c); /* steam_api.dll!SteamUtils */
void ac4_boot_SteamFriends(Cpu*c); /* steam_api.dll!SteamFriends */
void ac4_boot_SteamAPI_UnregisterCallback(Cpu*c); /* steam_api.dll!SteamAPI_UnregisterCallback */
void ac4_boot_SteamAPI_RegisterCallback(Cpu*c); /* steam_api.dll!SteamAPI_RegisterCallback */
#endif
