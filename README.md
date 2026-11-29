# UE5-Home-Assistant-Bridge
A bridge to send Unreal Engine 5 data to Home Assistant-controlled devices.

Add token to `Config/DefaultGame.ini`


```ps1
New-Item -ItemType SymbolicLink `
  -Path "C:\UnrealData\XRFFL_FL210726\Plugins\HomeAssistantBridge" `
  -Target "C:\Users\XRLab_Hiwi\Documents\GitHub\UE5-Home-Assistant-Bridge\HomeAssistantBridge"
```

```ps1
PS C:\WINDOWS\System32> & "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" HABTestEnv Win64 Development -Project="C:\UnrealData\HABTestEnv2\HABTestEnv2.uproject" -WaitMutex
```