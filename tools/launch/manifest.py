"""Static facts about a Crystal Maze installation (no game bytes).

Hashes come from docs/BINARY_INVENTORY.md. They identify the known build; a
mismatch is reported as a warning because other releases may exist.
"""

# Core files needed to start the game: path -> SHA-256 of the known build.
CORE_FILES = {
    "Maze.exe":
        "9bcdd69cbd42ff883d54a3745bd6a2d0ae84530829494acfd021cad218da1396",
    "WebDriver/webdriver.dll":
        "e439bdfdf03e01162ccd62107d7003e1228df90e8170c2467113674b26276c66",
    "WebDriver/wdengine.dll":
        "73f53b00a9802aa335cd0dcd1df1d465416f96e2fdc710a39a078d158a687536",
    "WebDriver/actorobject.dll":
        "e95533594f74caf6100e2a28a4d9d3417f18d0f6b9f848ff847d7428e578f0d2",
    "WebDriver/ObjectBundle.dll":
        "7e5ea7569d85ae6be4f2178c0926d6f8282ede87fec43599b1a319b7e6287525",
    "WebDriver/Sound.dll":
        "a6ab560004031eb30e4126f1ff409349263b00395d4f22523f4982c3dbe254fc",
    "WebDriver/dx5drv.dll":
        "5b3814df38c2dff72f6f51ec6160377f76f667b2ab55145a9698a0db1176e6c6",
    "WebDriver/dx7drv.dll":
        "20b4e7cb435197515c6a078edc9d69f117ec59f2e6d02682c3e0c52f3ce2f159",
    "SaveFileDLL.dll":
        "02a21d66f8f761e94e67cf8cd529ca5f7097a6c47bb334fed3bd2fcf4d185195",
    "wtap.dll":
        "93bbe798f3f90dab761ef878076acf338f66166e56e0378406b738838d1df9e0",
    "msvcp71.dll":
        "df96156f6a548fd6fe5672918de5ae4509d3c810a57bffd2a91de45a3ed5b23b",
    "msvcr71.dll":
        "8094af5ee310714caebccaeee7769ffb08048503ba478b879edfef5f1a24fefe",
}

# Present in a normal install but not hashed (data and configuration).
EXPECTED_DATA = ["Maze.wtgc", "WebDriver/wdcaps.ded", "media", "settings"]

# Installers and uninstallers are never executed by this project.
FORBIDDEN_TO_RUN = [
    "WTWebDriverInstall.exe", "unins000.exe", "Uninstall.exe",
]

# WebDriver COM registration the official installer would normally create.
# DllRegisterServer in webdriver.dll is a no-op (VA 67046d5b), so this is
# supplied externally. Value: InprocServer32 default + ThreadingModel.
WEBDRIVER_CLSID = "{FA13A9FA-CA9B-11D2-9780-00104B242EA3}"
WEBDRIVER_DLL = "WebDriver/webdriver.dll"
WEBDRIVER_THREADING = "Apartment"

# PE machine value for Intel 80386.
MACHINE_I386 = 0x14C
