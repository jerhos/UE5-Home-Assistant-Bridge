# UE5-Home-Assistant-Bridge
A bridge to send Unreal Engine 5 data to Home Assistant-controlled devices.

Add token to `Config/DefaultGame.ini`


```ps1
New-Item -ItemType SymbolicLink `
  -Path "C:\UnrealData\XRFFL_FL210726\Plugins\HomeAssistantBridge" `
  -Target "C:\Users\XRLab_Hiwi\Documents\GitHub\UE5-Home-Assistant-Bridge\HomeAssistantBridge"
```