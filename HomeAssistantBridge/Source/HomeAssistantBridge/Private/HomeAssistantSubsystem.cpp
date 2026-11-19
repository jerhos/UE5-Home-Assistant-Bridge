#include "HomeAssistantSubsystem.h"
#include "HomeAssistantSettings.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

void UHomeAssistantSubsystem::SetFanPercentage(int32 Percent)
{
    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();
    Percent = FMath::Clamp(Percent, 0, 100);

    TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
    Body->SetStringField(TEXT("entity_id"), Settings->FanEntityId);

    if (Percent == 0)
    {
        CallService(TEXT("fan"), TEXT("turn_off"), Body);
    }
    else
    {
        Body->SetNumberField(TEXT("percentage"), Percent);
        CallService(TEXT("fan"), TEXT("set_percentage"), Body);
    }
}

void UHomeAssistantSubsystem::CallService(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body)
{
    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();

    FString BodyString;
    auto Writer = TJsonWriterFactory<>::Create(&BodyString);
    FJsonSerializer::Serialize(Body, Writer);

    auto Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(FString::Printf(TEXT("%s/api/services/%s/%s"), *Settings->BaseUrl, *Domain, *Service));
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Settings->AccessToken);
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    Request->SetContentAsString(BodyString);
    Request->OnProcessRequestComplete().BindLambda(
        [](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
        {
            const int32 Code = Response.IsValid() ? Response->GetResponseCode() : -1;
            const FString Content = Response.IsValid() ? Response->GetContentAsString() : FString(TEXT("none"));
        });
    Request->ProcessRequest();
}