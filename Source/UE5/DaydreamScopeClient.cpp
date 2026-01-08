#include "DaydreamScopeClient.h"
#include "WebSocketsModule.h"
#include "Serialization/JsonSerializer.h"
#include "PixelStreamingPeerComponent.h"
#include "PixelStreamingMediaTexture.h"
#include "PixelStreamingDelegates.h"

UDaydreamScopeClient::UDaydreamScopeClient() { PrimaryComponentTick.bCanEverTick = false; }

void UDaydreamScopeClient::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (WebSocket && WebSocket->IsConnected()) WebSocket->Close();
    Super::EndPlay(EndPlayReason);
}

void UDaydreamScopeClient::ConnectToBridge()
{
    if (!FModuleManager::Get().IsModuleLoaded("WebSockets")) FModuleManager::Get().LoadModule("WebSockets");

    WebSocket = FWebSocketsModule::Get().CreateWebSocket(TEXT("ws://127.0.0.1:3000"));

    WebSocket->OnConnected().AddLambda([]() { UE_LOG(LogTemp, Log, TEXT("Bridge Connected")); });
    WebSocket->OnConnectionError().AddLambda([this](const FString& E) {
        UE_LOG(LogTemp, Error, TEXT("Bridge Connection Error: %s"), *E);
        OnConnectionError.Broadcast(E);
        });
    WebSocket->OnMessage().AddUObject(this, &UDaydreamScopeClient::HandleWebSocketMessage);

    WebSocket->Connect();
}

void UDaydreamScopeClient::RestartPipeline()
{
    if (PeerComponent) PeerComponent->DestroyComponent();
    PeerComponent = nullptr;
    ConnectToBridge();
}

void UDaydreamScopeClient::HandleWebSocketMessage(const FString& MsgString)
{
    TSharedPtr<FJsonObject> Json;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(MsgString);
    if (!FJsonSerializer::Deserialize(Reader, Json)) return;

    FString Type = Json->GetStringField("type");

    if (Type == "config") StartWebRTC(Json);
    else if (Type == "answer")
    {
        if (PeerComponent)
        {
            PeerComponent->ReceiveAnswer(Json->GetStringField("sdp"));
            // Defer broadcast to GameThread to be safe
            AsyncTask(ENamedThreads::GameThread, [this]() {
                bStreamIsActive = true;
                OnStreamReady.Broadcast();
                });
        }
    }
}

void UDaydreamScopeClient::StartWebRTC(const TSharedPtr<FJsonObject>& ConfigMsg)
{
    if (!VideoTexture) VideoTexture = NewObject<UPixelStreamingMediaTexture>(this);

    if (PeerComponent) PeerComponent->DestroyComponent();
    PeerComponent = NewObject<UPixelStreamingPeerComponent>(this);
    PeerComponent->RegisterComponent();
    PeerComponent->VideoSink = VideoTexture;

    FPixelStreamingRTCConfigWrapper Config;
    PeerComponent->SetConfig(Config);

    // Bind ICE Handler (The Candidate wrapper still exists but is simplified)
    PeerComponent->OnIceCandidate.AddDynamic(this, &UDaydreamScopeClient::HandleIceCandidate);

    // Create Offer returns a FPixelStreamingSDPWrapper in 5.5+
    auto OfferWrapper = PeerComponent->CreateOffer();

    // 1. Check if the raw pointer is valid
    if (OfferWrapper.SDP != nullptr)
    {
        std::string StdSdp;

        OfferWrapper.SDP->ToString(&StdSdp);

        FString LocalSdp = UTF8_TO_TCHAR(StdSdp.c_str());

        TSharedPtr<FJsonObject> OfferMsg = MakeShared<FJsonObject>();
        OfferMsg->SetStringField(TEXT("type"), TEXT("offer"));
        OfferMsg->SetStringField(TEXT("sdp"), LocalSdp);

        FString Payload;
        TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
        FJsonSerializer::Serialize(OfferMsg.ToSharedRef(), Writer);

        if (WebSocket && WebSocket->IsConnected())
        {
            WebSocket->Send(Payload);
            UE_LOG(LogTemp, Log, TEXT("Handshake: Offer sent successfully."));
        }
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("Handshake: PeerComponent returned a null SDP pointer."));
    }
}

void UDaydreamScopeClient::HandleIceCandidate(FPixelStreamingIceCandidateWrapper Candidate)
{
    TSharedPtr<FJsonObject> Msg = MakeShared<FJsonObject>();
    Msg->SetStringField("type", "iceCandidate");
    Msg->SetStringField("candidate", Candidate.SDP);
    Msg->SetStringField("sdpMid", Candidate.Mid);
    Msg->SetNumberField("sdpMLineIndex", Candidate.MLineIndex);

    FString Payload;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
    FJsonSerializer::Serialize(Msg.ToSharedRef(), Writer);

    if (WebSocket && WebSocket->IsConnected()) WebSocket->Send(Payload);
}

void UDaydreamScopeClient::TransitionToPrompt(FString NewPrompt, int32 Steps)
{
    TSharedPtr<FJsonObject> Msg = MakeShared<FJsonObject>();
    Msg->SetStringField("type", "transition");
    Msg->SetStringField("prompt", NewPrompt);
    Msg->SetNumberField("steps", Steps);

    FString Payload;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
    FJsonSerializer::Serialize(Msg.ToSharedRef(), Writer);

    if (WebSocket && WebSocket->IsConnected()) WebSocket->Send(Payload);
}

void UDaydreamScopeClient::UpdateLoraStrength(float Strength)
{
    // Clamp the value locally to be safe before sending
    float ClampedStrength = FMath::Clamp(Strength, 0.0f, 2.0f);
    
    TSharedPtr<FJsonObject> Msg = MakeShared<FJsonObject>();
    Msg->SetStringField("type", "updateLora");
    Msg->SetNumberField("scale", ClampedStrength);

    FString Payload;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
    FJsonSerializer::Serialize(Msg.ToSharedRef(), Writer);

    if (WebSocket && WebSocket->IsConnected()) WebSocket->Send(Payload);
}

void UDaydreamScopeClient::ResetGenerationCache()
{
    TSharedPtr<FJsonObject> Msg = MakeShared<FJsonObject>();
    Msg->SetStringField("type", "resetCache");

    FString Payload;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
    FJsonSerializer::Serialize(Msg.ToSharedRef(), Writer);

    if (WebSocket && WebSocket->IsConnected()) WebSocket->Send(Payload);
}

void UDaydreamScopeClient::SendParametersString(FString JsonString)
{
    if (WebSocket && WebSocket->IsConnected())
    {
        // Simply forward the JSON string. The Node.js server parses it
        // and decides whether to send it to the API based on the "type" field
        WebSocket->Send(JsonString);
    }
}