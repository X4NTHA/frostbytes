#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PixelStreamingPlayer/Public/PixelStreamingMediaTexture.h"
#include "PixelStreamingPeerComponent.h"
#include "IWebSocket.h"
#include "Dom/JsonObject.h"
#include "DaydreamScopeClient.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStreamReady);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnConnectionError, FString, ErrorMessage);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class FROSTBYTES_API UDaydreamScopeClient : public UActorComponent
{
    GENERATED_BODY()

public:
    UDaydreamScopeClient();
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<UPixelStreamingMediaTexture> VideoTexture;

    UPROPERTY(BlueprintAssignable)
    FOnStreamReady OnStreamReady;

    UPROPERTY(BlueprintAssignable)
    FOnConnectionError OnConnectionError;

    UFUNCTION(BlueprintCallable)
    void ConnectToBridge();

    UFUNCTION(BlueprintCallable)
    void RestartPipeline();

    UFUNCTION(BlueprintCallable)
    void TransitionToPrompt(FString NewPrompt, int32 Steps = 10);

    UFUNCTION(BlueprintCallable)
    void UpdateLoraStrength(float Strength);

    UFUNCTION(BlueprintCallable)
    void ResetGenerationCache();

    UFUNCTION(BlueprintCallable)
    void SendParametersString(FString JsonString);

    UFUNCTION(BlueprintPure)
    bool IsStreamReady() const { return bStreamIsActive; }

private:
    bool bStreamIsActive = false;
    TSharedPtr<IWebSocket> WebSocket;

    UPROPERTY()
    TObjectPtr<UPixelStreamingPeerComponent> PeerComponent;

    void SetupWebSocket();
    void HandleWebSocketMessage(const FString& MsgString);
    void StartWebRTC(const TSharedPtr<FJsonObject>& ConfigMsg);

    UFUNCTION()
    void HandleIceCandidate(FPixelStreamingIceCandidateWrapper Candidate);
};