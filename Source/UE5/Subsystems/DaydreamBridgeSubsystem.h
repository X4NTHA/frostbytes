#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DaydreamScopeClient.h" 
#include "DaydreamBridgeSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogDaydreamBridge, Log, All);

// Delegate to notify Blueprints when data is sent (for Status Dot)
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDaydreamDataSent);

// Re-expose delegates for Manager convenience
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBridgeError, FString, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBridgeStreamReady);

UCLASS()
class FROSTBYTES_API UDaydreamBridgeSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // --- Events ---
    UPROPERTY(BlueprintAssignable, Category = "Daydream Events")
    FOnDaydreamDataSent OnDataSent;

    UPROPERTY(BlueprintAssignable, Category = "Daydream Events")
    FOnBridgeError OnBridgeError;

    UPROPERTY(BlueprintAssignable, Category = "Daydream Events")
    FOnBridgeStreamReady OnBridgeStreamReady;

    // --- Control API ---

    UFUNCTION(BlueprintCallable, Category = "Daydream")
    void Connect();

    UFUNCTION(BlueprintCallable, Category = "Daydream")
    void RestartSession();

    // Sends a smooth transition request (Subject Change)
    UFUNCTION(BlueprintCallable, Category = "Daydream")
    void TriggerTransition(FString NewPrompt, int32 Steps = 10);

    // Standard instant update
    UFUNCTION(BlueprintCallable, Category = "Daydream")
    void UpdatePrompt(FString NewPrompt);

    // Live LoRA adjustment
    UFUNCTION(BlueprintCallable, Category = "Daydream")
    void UpdateLoRA(float Strength);

    // Panic Button
    UFUNCTION(BlueprintCallable, Category = "Daydream")
    void ResetCache();

    // Sends generic parameters via JSON string
    UFUNCTION(BlueprintCallable, Category = "Daydream")
    void SendArbitraryJSON(FString JsonString);

    // Accessor for the Texture (For Material binding)
    UFUNCTION(BlueprintPure, Category = "Daydream")
    UTexture* GetVideoTexture() const;

    UFUNCTION(BlueprintPure, Category = "Daydream")
    bool IsConnected() const;

    // Passthroughs
    UFUNCTION()
    void HandleClientError(FString ErrorMsg);

    UFUNCTION()
    void HandleStreamReady();

private:
    UPROPERTY()
    UDaydreamScopeClient* ScopeClient;
};