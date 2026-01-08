#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Networking.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "Common/UdpSocketReceiver.h"
#include "CodeDisplaySubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogFrostCode, Log, All);

/**
 * Broadcasts when new code is received from Pulsar.
 * WBP_CodeTerminal Text Block binds to this.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCodeReceivedSignature, FString, CodeText);

UCLASS()
class FROSTBYTES_API UCodeDisplaySubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // --- Lifecycle ---
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // --- Blueprint API ---

    /** Starts listening for UDP packets from Pulsar */
    UFUNCTION(BlueprintCallable, Category = "FrostBytes|Code")
    bool StartListening(int32 Port = 7000);

    /** Stops the listener */
    UFUNCTION(BlueprintCallable, Category = "FrostBytes|Code")
    void StopListening();

    /** Debug: Simulate receiving code (useful for testing UI without Pulsar open) */
    UFUNCTION(BlueprintCallable, Category = "FrostBytes|Code")
    void SimulateCodeInput(FString MockCode);

    // --- Events ---
    UPROPERTY(BlueprintAssignable, Category = "FrostBytes|Events")
    FOnCodeReceivedSignature OnCodeReceived;

private:
    FSocket* ListenerSocket;
    FUdpSocketReceiver* UDPReceiver;

    // TRw callback from the background thread
    void HandleUDPReceive(const FArrayReaderPtr& ArrayReaderPtr, const FIPv4Endpoint& EndPt);
};