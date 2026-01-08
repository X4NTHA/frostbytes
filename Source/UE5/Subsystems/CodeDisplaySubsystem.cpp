#include "Subsystems/CodeDisplaySubsystem.h"
#include "Async/Async.h"

DEFINE_LOG_CATEGORY(LogFrostCode);

void UCodeDisplaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    ListenerSocket = nullptr;
    UDPReceiver = nullptr;
    StartListening(7000);
}

void UCodeDisplaySubsystem::Deinitialize()
{
    StopListening();
    Super::Deinitialize();
}

bool UCodeDisplaySubsystem::StartListening(int32 Port)
{
    if (UDPReceiver) return true;

    ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!SocketSubsystem) return false;

    FIPv4Endpoint Endpoint(FIPv4Address::Any, Port);

    ListenerSocket = SocketSubsystem->CreateSocket(NAME_DGram, TEXT("PulsarUDPListener"), false);
    if (!ListenerSocket) return false;

    ListenerSocket->SetReuseAddr(true);
    ListenerSocket->Bind(*Endpoint.ToInternetAddr());
    ListenerSocket->SetNonBlocking(true);

    UDPReceiver = new FUdpSocketReceiver(ListenerSocket, FTimespan::FromMilliseconds(100), TEXT("PulsarUDPReceiver"));
    UDPReceiver->OnDataReceived().BindUObject(this, &UCodeDisplaySubsystem::HandleUDPReceive);

    UDPReceiver->Start();
    UE_LOG(LogFrostCode, Log, TEXT("Code Listener Started on Port %d"), Port);
    return true;
}

void UCodeDisplaySubsystem::StopListening()
{
    if (UDPReceiver)
    {
        UDPReceiver->Stop();
        delete UDPReceiver;
        UDPReceiver = nullptr;
    }
    if (ListenerSocket)
    {
        ListenerSocket->Close();
        ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(ListenerSocket);
        ListenerSocket = nullptr;
    }
}

void UCodeDisplaySubsystem::HandleUDPReceive(const FArrayReaderPtr& ArrayReaderPtr, const FIPv4Endpoint& EndPt)
{
    int32 BytesRead = ArrayReaderPtr->TotalSize();
    if (BytesRead <= 0) return;

    uint8* Data = ArrayReaderPtr->GetData();

    // Manual UTF8 conversion for safety
    int32 DestLen = FUTF8ToTCHAR_Convert::ConvertedLength((const char*)Data, BytesRead);
    TArray<TCHAR> Chars;
    Chars.AddUninitialized(DestLen + 1);
    FUTF8ToTCHAR_Convert::Convert(Chars.GetData(), DestLen, (const char*)Data, BytesRead);
    Chars[DestLen] = 0;

    FString ReceivedText = FString(Chars.GetData());

    TWeakObjectPtr<UCodeDisplaySubsystem> WeakThis(this);
    AsyncTask(ENamedThreads::GameThread, [WeakThis, ReceivedText]()
        {
            if (UCodeDisplaySubsystem* StrongThis = WeakThis.Get())
            {
                StrongThis->OnCodeReceived.Broadcast(ReceivedText);
            }
        });
}

void UCodeDisplaySubsystem::SimulateCodeInput(FString MockCode)
{
    OnCodeReceived.Broadcast(MockCode);
}