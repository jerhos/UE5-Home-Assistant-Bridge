#include "HomeAssistantSubsystem.h"
#include "HomeAssistantSettings.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "WebSocketsModule.h"
#include "IWebSocket.h"
#include "Engine/GameInstance.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogHomeAssistant, Log, All);

namespace
{
    FString JsonToString(const TSharedRef<FJsonObject>& Object)
    {
        FString Out;
        TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
            TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
        FJsonSerializer::Serialize(Object, Writer);
        return Out;
    }
}

void UHomeAssistantSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (GetDefault<UHomeAssistantSettings>()->bAutoConnect)
    {
        Connect();
    }
}

void UHomeAssistantSubsystem::Deinitialize()
{
    Disconnect();
    Super::Deinitialize();
}

void UHomeAssistantSubsystem::SetFanPercentage(int32 Percent)
{
    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();

    TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("entity_id"), Settings->FanEntityId);
    Body->SetNumberField(TEXT("percentage"), FMath::Clamp(Percent, 0, 100));
    CallService(TEXT("fan"), TEXT("set_percentage"), Body);
}

void UHomeAssistantSubsystem::UpdateFanFromState(const TSharedPtr<FJsonObject>& StateObj)
{
    if (!StateObj.IsValid())
    {
        return;
    }

    FString State;
    StateObj->TryGetStringField(TEXT("state"), State);
    const bool bOn = State == TEXT("on");

    int32 Percent = 0;
    const TSharedPtr<FJsonObject>* Attrs = nullptr;
    if (bOn && StateObj->TryGetObjectField(TEXT("attributes"), Attrs))
    {
        double P = 0.0; // "percentage" can be null, which makes this return false
        if ((*Attrs)->TryGetNumberField(TEXT("percentage"), P))
        {
            Percent = FMath::Clamp(FMath::RoundToInt(P), 0, 100);
        }
    }

    if (bFanStateKnown && bOn == bFanOn && Percent == FanPercentage)
    {
        return;
    }

    bFanStateKnown = true;
    bFanOn = bOn;
    FanPercentage = Percent;
    OnFanChanged.Broadcast(FanPercentage, bFanOn);
}

void UHomeAssistantSubsystem::Connect()
{
    if (ConnectionState != EHomeAssistantConnectionState::Disconnected)
    {
        return;
    }

    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();
    const FString Url = BuildWebSocketUrl(Settings->BaseUrl);

    if (Url.IsEmpty() || Settings->AccessToken.IsEmpty())
    {
        UE_LOG(LogHomeAssistant, Warning, TEXT("Base URL or access token is not configured (Project Settings > Plugins > Home Assistant)."));
        return;
    }

    bWantConnection = true;
    if (GetGameInstance())
    {
        GetGameInstance()->GetTimerManager().ClearTimer(ReconnectTimer);
    }

    DestroySocket();

    Socket = FWebSocketsModule::Get().CreateWebSocket(Url);
    Socket->OnConnected().AddUObject(this, &UHomeAssistantSubsystem::HandleConnected);
    Socket->OnConnectionError().AddUObject(this, &UHomeAssistantSubsystem::HandleConnectionError);
    Socket->OnClosed().AddUObject(this, &UHomeAssistantSubsystem::HandleClosed);
    Socket->OnMessage().AddUObject(this, &UHomeAssistantSubsystem::HandleMessage);

    UE_LOG(LogHomeAssistant, Log, TEXT("Connecting WebSocket: %s"), *Url);
    SetState(EHomeAssistantConnectionState::Connecting);
    Socket->Connect();
}

void UHomeAssistantSubsystem::Disconnect()
{
    bWantConnection = false;

    if (UGameInstance* GI = GetGameInstance())
    {
        GI->GetTimerManager().ClearTimer(ReconnectTimer);
    }

    const bool bWasConnected = Socket.IsValid() && Socket->IsConnected();
    if (bWasConnected)
    {
        Socket->Close(1000, TEXT("Client disconnect"));
    }

    DestroySocket();
    ClearPending(false);
    SetState(EHomeAssistantConnectionState::Disconnected);
}

#pragma region CallServices
void UHomeAssistantSubsystem::CallService(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body)
{
    const bool bUseWs = GetDefault<UHomeAssistantSettings>()->bPreferWebSocket && IsWebSocketReady();
    if (bUseWs)
    {
        CallServiceWebSocket(Domain, Service, Body);
    }
    else
    {
        UE_LOG(LogHomeAssistant, Warning, TEXT("Falling back to HTTP request mode."));
        CallServiceHttp(Domain, Service, Body);
    }
}

void UHomeAssistantSubsystem::CallServiceWebSocket(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body)
{
    TSharedRef<FJsonObject> Command = MakeShared<FJsonObject>();
    Command->SetStringField(TEXT("type"), TEXT("call_service"));
    Command->SetStringField(TEXT("domain"), Domain);
    Command->SetStringField(TEXT("service"), Service);
    Command->SetObjectField(TEXT("service_data"), Body);

    const FString CommandString = JsonToString(Command);

    const int32 Id = SendCommand(Command, [Domain, Service](bool bSuccess, const TSharedPtr<FJsonObject>& Message)
    {
        if (!Message.IsValid())
        {
            UE_LOG(LogHomeAssistant, Warning, TEXT("WS call_service %s.%s: no response (connection lost)."), *Domain, *Service);
            return;
        }

        const FString Content = JsonToString(Message.ToSharedRef());

        if (bSuccess)
        {
            UE_LOG(LogHomeAssistant, Log, TEXT("WS response: %s.%s success=true, content=%s"),
                *Domain, *Service, *Content);
        }
        else
        {
            FString ErrCode, ErrMsg;
            const TSharedPtr<FJsonObject>* ErrObj = nullptr;
            if (Message->TryGetObjectField(TEXT("error"), ErrObj))
            {
                (*ErrObj)->TryGetStringField(TEXT("code"), ErrCode);
                (*ErrObj)->TryGetStringField(TEXT("message"), ErrMsg);
            }
            UE_LOG(LogHomeAssistant, Warning, TEXT("WS response: %s.%s success=false, code=%s, message=%s, content=%s"),
                *Domain, *Service, *ErrCode, *ErrMsg, *Content);
        }
    });

    UE_LOG(LogHomeAssistant, Log, TEXT("Sending WS command (id=%d): %s"), Id, *CommandString);
}

void UHomeAssistantSubsystem::CallServiceHttp(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body)
{
    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();

    FString BaseUrl = Settings->BaseUrl;
    BaseUrl.TrimStartAndEndInline();
    while (BaseUrl.EndsWith(TEXT("/")))
    {
        BaseUrl.LeftChopInline(1);
    }

    if (BaseUrl.IsEmpty() || Settings->AccessToken.IsEmpty())
    {
        UE_LOG(LogHomeAssistant, Warning, TEXT("Base URL or access token is not configured (Project Settings > Plugins > Home Assistant)."));
        return;
    }

    FString BodyString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyString);
    if (!FJsonSerializer::Serialize(Body, Writer))
    {
        UE_LOG(LogHomeAssistant, Error, TEXT("Failed to serialize request body."));
        return;
    }

    const FString Url = FString::Printf(TEXT("%s/api/services/%s/%s"), *BaseUrl, *Domain, *Service);

    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(Url);
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *Settings->AccessToken));
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    Request->SetContentAsString(BodyString);
    Request->OnProcessRequestComplete().BindLambda(
        [](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
        {
            const int32 Code = Response.IsValid() ? Response->GetResponseCode() : -1;
            const FString Content = Response.IsValid() ? Response->GetContentAsString() : FString(TEXT("none"));

            UE_LOG(LogHomeAssistant, Log, TEXT("Response received: success=%s, code=%d, content=%s"),
                bOk ? TEXT("true") : TEXT("false"), Code, *Content);
        });

    UE_LOG(LogHomeAssistant, Log, TEXT("Sending request: POST %s, body=%s"), *Url, *BodyString);
    Request->ProcessRequest();
}
#pragma endregion CallServices

#pragma region WebSocket
FString UHomeAssistantSubsystem::BuildWebSocketUrl(const FString& InBaseUrl)
{
    FString Url = InBaseUrl;
    Url.TrimStartAndEndInline();
    while (Url.EndsWith(TEXT("/")))
    {
        Url.LeftChopInline(1);
    }
    if (Url.IsEmpty())
    {
        return FString();
    }

    if (Url.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
    {
        Url = TEXT("wss://") + Url.RightChop(8);
    }
    else if (Url.StartsWith(TEXT("http://"), ESearchCase::IgnoreCase))
    {
        Url = TEXT("ws://") + Url.RightChop(7);
    }
    else if (!Url.StartsWith(TEXT("ws://"), ESearchCase::IgnoreCase) && !Url.StartsWith(TEXT("wss://"), ESearchCase::IgnoreCase))
    {
        Url = TEXT("ws://") + Url;
    }

    return Url + TEXT("/api/websocket");
}

void UHomeAssistantSubsystem::SetState(EHomeAssistantConnectionState NewState)
{
    if (ConnectionState == NewState)
    {
        return;
    }
    ConnectionState = NewState;
    OnConnectionStateChanged.Broadcast(NewState);
}

void UHomeAssistantSubsystem::DestroySocket()
{
    if (!Socket.IsValid())
    {
        return;
    }

    Socket->OnConnected().RemoveAll(this);
    Socket->OnConnectionError().RemoveAll(this);
    Socket->OnClosed().RemoveAll(this);
    Socket->OnMessage().RemoveAll(this);

    if (Socket->IsConnected())
    {
        Socket->Close(1000, TEXT("Client disconnect"));
    }


    if (UGameInstance* GI = GetGameInstance())
    {
        GI->GetTimerManager().SetTimerForNextTick([Old = MoveTemp(Socket)]() mutable { Old.Reset(); });
    }
    Socket.Reset();
}

void UHomeAssistantSubsystem::ClearPending(bool bSuccess)
{
    TMap<int32, FWsResultCallback> Local = MoveTemp(PendingResults);
    PendingResults.Reset();
    for (auto& Pair : Local)
    {
        if (Pair.Value)
        {
            Pair.Value(bSuccess, nullptr);
        }
    }
}

void UHomeAssistantSubsystem::ScheduleReconnect()
{
    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();
    UGameInstance* GI = GetGameInstance();
    if (!bWantConnection || !Settings->bAutoReconnect || !GI)
    {
        return;
    }

    UE_LOG(LogHomeAssistant, Log, TEXT("Reconnecting in %.1fs..."), Settings->ReconnectDelaySeconds);
    GI->GetTimerManager().SetTimer(ReconnectTimer,
        FTimerDelegate::CreateWeakLambda(this, [this]() { Connect(); }),
        Settings->ReconnectDelaySeconds, false);
}

void UHomeAssistantSubsystem::SendRaw(const TSharedRef<FJsonObject>& Message)
{
    if (Socket.IsValid() && Socket->IsConnected())
    {
        Socket->Send(JsonToString(Message));
    }
}

int32 UHomeAssistantSubsystem::SendCommand(const TSharedRef<FJsonObject>& Command, FWsResultCallback Callback)
{
    if (!IsWebSocketReady())
    {
        UE_LOG(LogHomeAssistant, Warning, TEXT("SendCommand called while WebSocket is not ready."));
        if (Callback)
        {
            Callback(false, nullptr);
        }
        return INDEX_NONE;
    }

    const int32 Id = NextMessageId++;
    Command->SetNumberField(TEXT("id"), Id);

    if (Callback)
    {
        PendingResults.Add(Id, MoveTemp(Callback));
    }

    SendRaw(Command);
    return Id;
}

void UHomeAssistantSubsystem::HandleConnected()
{
    UE_LOG(LogHomeAssistant, Log, TEXT("WebSocket connected, waiting for auth_required."));
    SetState(EHomeAssistantConnectionState::Authenticating);
}

void UHomeAssistantSubsystem::HandleConnectionError(const FString& Error)
{
    UE_LOG(LogHomeAssistant, Warning, TEXT("WebSocket connection error: %s"), *Error);

    DestroySocket();
    ClearPending(false);
    SetState(EHomeAssistantConnectionState::Disconnected);
    ScheduleReconnect();
}

void UHomeAssistantSubsystem::HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean)
{
    UE_LOG(LogHomeAssistant, Log, TEXT("WebSocket closed: code=%d, reason=%s, clean=%s"),
        StatusCode, *Reason, bWasClean ? TEXT("true") : TEXT("false"));

    DestroySocket();
    ClearPending(false);
    SetState(EHomeAssistantConnectionState::Disconnected);
    ScheduleReconnect();
}

void UHomeAssistantSubsystem::HandleMessage(const FString& Message)
{
    TSharedPtr<FJsonObject> Json;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Message);
    if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
    {
        UE_LOG(LogHomeAssistant, Warning, TEXT("Received invalid JSON over WebSocket."));
        return;
    }

    FString Type;
    Json->TryGetStringField(TEXT("type"), Type);

    if (Type == TEXT("auth_required"))
    {
        TSharedRef<FJsonObject> Auth = MakeShared<FJsonObject>();
        Auth->SetStringField(TEXT("type"), TEXT("auth"));
        Auth->SetStringField(TEXT("access_token"), GetDefault<UHomeAssistantSettings>()->AccessToken);
        SendRaw(Auth);
    }
    else if (Type == TEXT("auth_ok"))
    {
        UE_LOG(LogHomeAssistant, Log, TEXT("WebSocket authenticated."));

        NextMessageId = 1;
        PendingResults.Reset();
        SetState(EHomeAssistantConnectionState::Ready);

        TSharedRef<FJsonObject> Sub = MakeShared<FJsonObject>();
        Sub->SetStringField(TEXT("type"), TEXT("subscribe_events"));
        TSharedRef<FJsonObject> GetStates = MakeShared<FJsonObject>();
        GetStates->SetStringField(TEXT("type"), TEXT("get_states"));
        SendCommand(GetStates, [this](bool bSuccess, const TSharedPtr<FJsonObject>& Message)
        {
            if (!bSuccess || !Message.IsValid())
            {
                return;
                
            }
        
            const FString FanId = GetDefault<UHomeAssistantSettings>()->FanEntityId;
            const TArray<TSharedPtr<FJsonValue>>* States = nullptr;
            if (!Message->TryGetArrayField(TEXT("result"), States))
            {
                return;
            }
        
            for (const TSharedPtr<FJsonValue>& Value : *States)
            {
                const TSharedPtr<FJsonObject>* Obj = nullptr;
                FString Id;
                if (Value->TryGetObject(Obj) && (*Obj)->TryGetStringField(TEXT("entity_id"), Id) && Id == FanId)
                {
                    UpdateFanFromState(*Obj);
                    break;
                }
            }
        });
        Sub->SetStringField(TEXT("event_type"), TEXT("state_changed"));
        EventSubscriptionId = SendCommand(Sub, [](bool bSuccess, const TSharedPtr<FJsonObject>&)
        {
            UE_LOG(LogHomeAssistant, Log, TEXT("Subscribed to state_changed: %s"), bSuccess ? TEXT("ok") : TEXT("failed"));
        });
    }
    else if (Type == TEXT("auth_invalid"))
    {
        FString Msg;
        Json->TryGetStringField(TEXT("message"), Msg);
        UE_LOG(LogHomeAssistant, Error, TEXT("WebSocket authentication failed: %s"), *Msg);

        bWantConnection = false;
    }
    else if (Type == TEXT("result"))
    {
        double IdNum = 0;
        if (Json->TryGetNumberField(TEXT("id"), IdNum))
        {
            FWsResultCallback Callback;
            if (PendingResults.RemoveAndCopyValue(static_cast<int32>(IdNum), Callback) && Callback)
            {
                bool bSuccess = false;
                Json->TryGetBoolField(TEXT("success"), bSuccess);
                Callback(bSuccess, Json);
            }
        }
    }
    else if (Type == TEXT("event"))
    {
        double IdNum = 0;
        if (Json->TryGetNumberField(TEXT("id"), IdNum) && static_cast<int32>(IdNum) == EventSubscriptionId)
        {
            const TSharedPtr<FJsonObject>* Event = nullptr;
            if (Json->TryGetObjectField(TEXT("event"), Event))
            {
                HandleStateChangedEvent(*Event);
            }
        }
        UE_LOG(LogHomeAssistant, Log, TEXT("WS event id=%d (subscription id=%d)"), static_cast<int32>(IdNum), EventSubscriptionId);
    }
}

void UHomeAssistantSubsystem::HandleStateChangedEvent(const TSharedPtr<FJsonObject>& Event)
{
    const TSharedPtr<FJsonObject>* Data = nullptr;
    if (!Event->TryGetObjectField(TEXT("data"), Data))
    {
        return;
    }

    FString EntityId;
    (*Data)->TryGetStringField(TEXT("entity_id"), EntityId);
    UE_LOG(LogHomeAssistant, Log, TEXT("state_changed: %s (configured fan: %s)"),
    *EntityId, *GetDefault<UHomeAssistantSettings>()->FanEntityId);

    FString OldState, NewState, AttributesJson;

    const TSharedPtr<FJsonObject>* OldObj = nullptr;
    if ((*Data)->TryGetObjectField(TEXT("old_state"), OldObj))
    {
        (*OldObj)->TryGetStringField(TEXT("state"), OldState);
    }

    const TSharedPtr<FJsonObject>* NewObj = nullptr;
    if ((*Data)->TryGetObjectField(TEXT("new_state"), NewObj))
    {
        (*NewObj)->TryGetStringField(TEXT("state"), NewState);

        const TSharedPtr<FJsonObject>* Attrs = nullptr;
        if ((*NewObj)->TryGetObjectField(TEXT("attributes"), Attrs))
        {
            AttributesJson = JsonToString(Attrs->ToSharedRef());
        }

        if (EntityId == GetDefault<UHomeAssistantSettings>()->FanEntityId)
        {
            UpdateFanFromState(*NewObj);
        }
    }

    OnEntityStateChanged.Broadcast(EntityId, OldState, NewState, AttributesJson);
}
#pragma endregion WebSocket