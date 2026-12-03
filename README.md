# UE5-Home-Assistant-Bridge
A bridge to send Unreal Engine 5 data to Home Assistant-controlled devices.

Add token to `Config/DefaultGame.ini`


```ps1
New-Item -ItemType SymbolicLink `
  -Path "C:\UnrealData\XRFFL_FL210726\Plugins\HomeAssistantBridge" `
  -Target "C:\Users\XRLab_Hiwi\Documents\GitHub\UE5-Home-Assistant-Bridge\HomeAssistantBridge"
```

```ps1
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" HABTestEnvEditor Win64 Development -Project="C:\UnrealData\HABTestEnv2 5.8\HABTestEnv2.uproject" -WaitMutex
```

```
PS C:\WINDOWS\system32> Get-ChildItem -Path C:\ -Recurse -Filter "UnrealEditor-HomeAssistantBridge*" -ErrorAction SilentlyContinue | Select-Object FullName, LastWriteTime

FullName
--------
C:\UnrealData\HABTestEnv2 5.8\Binaries\Win64\UnrealEditor-HomeAssistantBridge.dll
C:\UnrealData\HABTestEnv2 5.8\Binaries\Win64\UnrealEditor-HomeAssistantBridge.pdb
C:\UnrealData\HABTestEnv2 5.8\Intermediate\External\Build\Win64\x64\UnrealEditor\Development\HomeAssistantBridge\Unr...
C:\UnrealData\HABTestEnv2 5.8\Intermediate\External\Build\Win64\x64\UnrealEditor\Development\HomeAssistantBridge\Unr...
C:\UnrealData\HABTestEnv2 5.8\Intermediate\External\Build\Win64\x64\UnrealEditor\Development\HomeAssistantBridge\Unr...
C:\UnrealData\HABTestEnv2 5.8\Intermediate\External\Build\Win64\x64\UnrealEditor\Development\HomeAssistantBridge\Unr...
C:\UnrealData\HABTestEnv2 5.8\Intermediate\External\Build\Win64\x64\UnrealEditor\Development\HomeAssistantBridge\Unr...
```