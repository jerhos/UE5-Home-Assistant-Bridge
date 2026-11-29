#include "HomeAssistantSubsystem.h"
#include "HomeAssistantSettings.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogHomeAssistant, Log, All);

void UHomeAssistantSubsystem::SetFanPercentage(int32 Percent)
{
    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();

    TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("entity_id"), Settings->FanEntityId);
    Body->SetNumberField(TEXT("percentage"), FMath::Clamp(Percent, 0, 100));
    CallService(TEXT("fan"), TEXT("set_percentage"), Body);
}

void UHomeAssistantSubsystem::CallService(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body)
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

    // Don't log the token; the URL and body are safe to log.
    UE_LOG(LogHomeAssistant, Log, TEXT("Sending request: POST %s, body=%s"), *Url, *BodyString);
    Request->ProcessRequest();
}