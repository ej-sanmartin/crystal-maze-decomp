"""Static tables for the census: API categories and exception APIs.

Categories are a coarse reading of what an import is for (by DLL, then by
name); they steer reporting, not behaviour. Unknown stays "other".
"""
import re

DLL_CATEGORY = {
    "ddraw.dll": "graphics", "d3d8.dll": "graphics", "d3d9.dll": "graphics",
    "opengl32.dll": "graphics", "gdi32.dll": "graphics",
    "avifil32.dll": "graphics", "msvfw32.dll": "graphics",
    "dsound.dll": "audio", "msacm32.dll": "audio", "winmm.dll": "audio",
    "ole32.dll": "com", "oleaut32.dll": "com", "atl.dll": "com",
    "dinput.dll": "input", "dinput8.dll": "input", "user32.dll": "window",
    "ws2_32.dll": "network", "wsock32.dll": "network",
    "wininet.dll": "network", "iphlpapi.dll": "network",
    "shlwapi.dll": "filesystem", "shell32.dll": "shell",
    "advapi32.dll": "registry", "version.dll": "system",
    "msvcrt.dll": "crt", "msvcp60.dll": "crt", "msvcp71.dll": "crt",
    "msvcr71.dll": "crt", "ucrtbase.dll": "crt",
}
FILE_API = re.compile(
    r"^(CreateFile|ReadFile|WriteFile|SetFilePointer|GetFile|FindFirst|"
    r"FindNext|FindClose|DeleteFile|MoveFile|CopyFile|CreateDirectory|"
    r"RemoveDirectory|GetTempPath|GetTempFileName|GetFullPathName|"
    r"GetCurrentDirectory|SetCurrentDirectory|GetModuleFileName|"
    r"CreateFileMapping|MapViewOfFile|UnmapViewOfFile|FlushFileBuffers|"
    r"SetEndOfFile|GetDiskFreeSpace|GetDriveType|SetFileAttributes|"
    r"GetLogicalDrives|GetVolumeInformation)")
MEM_API = re.compile(
    r"^(Heap|Virtual|Global|Local)(Alloc|Free|Re|Lock|Unlock|Size|Create|"
    r"Destroy|Protect|Query)")
SYNC_API = re.compile(
    r"^(Create|Open|Set|Reset|Release|Wait|Enter|Leave|Initialize|Delete|"
    r"Interlocked|Sleep|TlsAlloc|TlsFree|TlsGet|TlsSet)(Thread|Event|Mutex|"
    r"Semaphore|Critical|Multiple|Single|Ex|$)|^Tls|^Interlocked|^Sleep")
CRT_FILE = re.compile(
    r"^_?(fopen|fclose|fread|fwrite|fseek|ftell|fgets|fputs|fprintf|fscanf|"
    r"fflush|_open|_read|_write|_close|_lseek|_stat|remove|rename|tmpfile)")
EXCEPTION_NAMES = {
    "RaiseException", "SetUnhandledExceptionFilter",
    "UnhandledExceptionFilter", "RtlUnwind", "AddVectoredExceptionHandler",
    "__CxxFrameHandler", "__CxxFrameHandler3", "_CxxThrowException",
    "__CxxThrowException", "_except_handler3", "_except_handler4_common",
    "__except_handler3", "_EH_prolog", "_local_unwind2", "_global_unwind2",
    "_setjmp3", "_setjmp", "longjmp", "__CxxDetectRethrow",
    "__CxxQueryExceptionSize", "terminate", "_set_se_translator",
    "set_terminate", "_CxxFrameHandler", "SetErrorMode"}


def category(dll, name):
  """Coarse category of an import (see module docstring)."""
  dll = dll.lower()
  if dll == "kernel32.dll":
    if FILE_API.match(name):
      return "filesystem"
    if MEM_API.match(name):
      return "memory"
    if SYNC_API.match(name):
      return "threading"
    if name in EXCEPTION_NAMES:
      return "exception"
    return "process/system"
  if dll in ("msvcrt.dll", "msvcp60.dll", "msvcp71.dll", "msvcr71.dll",
             "ucrtbase.dll"):
    if CRT_FILE.match(name):
      return "filesystem"
    if name in EXCEPTION_NAMES:
      return "exception"
    return "crt"
  return DLL_CATEGORY.get(dll, "other")


def is_exception_api(name):
  """True for imports that signal structured or C++ exception use."""
  return name in EXCEPTION_NAMES


DIRECTX_GUIDS = {  # little-endian GUID bytes are searched in module data
    "IDirectDraw": "6C14DB80-A733-11CE-A521-0020AF0BE560",
    "IDirectDraw2": "B3A6F3E0-2B43-11CF-A2DE-00AA00B93356",
    "IDirectDraw4": "9C59509A-39BA-11D1-8C4A-00C04FD930C5",
    "IDirectDraw7": "15E65EC0-3B9C-11D2-B92F-00609797EA5B",
    "IDirectDrawSurface7": "06675A80-3B9B-11D2-B92F-00609797EA5B",
    "IDirect3D7": "F5049E77-4861-11D2-A407-00A0C90629A8",
    "IDirect3DHALDevice": "84E63DE0-46AA-11CF-816F-0000C020156E",
    "IDirect3DTnLHalDevice": "F5049E78-4861-11D2-A407-00A0C90629A8",
    "IDirect3DRGBDevice": "A4665C60-2673-11CF-A2D6-00AA00B93356",
    "IDirectSound": "279AFA83-4981-11CE-A521-0020AF0BE560",
    "IDirectSound8": "C50A7E93-F395-4834-9EF6-7FA99DE50966",
    "IDirectInput7A": "9A4CB684-236D-11D3-8E9D-00C04F6844AE",
    "IDirectInput8A": "BF798030-483A-4DA2-AA99-5D64ED369700",
    "IUnknown": "00000000-0000-0000-C000-000000000046",
    "IClassFactory": "00000001-0000-0000-C000-000000000046",
    "IPersist": "0000010C-0000-0000-C000-000000000046",
    "IDispatch": "00020400-0000-0000-C000-000000000046",
    "IProvideClassInfo2": "A6BC3AC0-DBAA-11CE-9DE3-00AA004BB851",
}


def guid_bytes(text):
  """Little-endian in-memory bytes of a GUID string."""
  import uuid
  return uuid.UUID(text).bytes_le
