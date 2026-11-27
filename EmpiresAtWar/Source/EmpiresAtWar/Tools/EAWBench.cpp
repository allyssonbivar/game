#include "Tools/EAWBench.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "LandscapeProxy.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderCore.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

AEAWBench::AEAWBench()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void AEAWBench::BeginPlay()
{
	Super::BeginPlay();
	FString List = TEXT("0,0.25,0.5,1");
	FParse::Value(FCommandLine::Get(), TEXT("EAWBench="), List, false);   // false: nao parar na virgula
	TArray<FString> Parts;
	List.ParseIntoArray(Parts, TEXT(","));
	for (const FString& P : Parts) { Phases.Add(FCString::Atof(*P)); }

	// Sem trava de FPS (o editor em -game usa "smooth frame rate" ate 62 FPS).
	if (GEngine)
	{
		GEngine->bSmoothFrameRate = false;
		GEngine->Exec(GetWorld(), TEXT("r.VSync 0"));
		GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
		GEngine->Exec(GetWorld(), TEXT("stat fps"));
		GEngine->Exec(GetWorld(), TEXT("stat unit"));
	}
	// Sem input durante a medicao (a tecla B criaria um bot no meio do teste).
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->DisableInput(PC);
		PC->SetIgnoreLookInput(true);
		PC->SetIgnoreMoveInput(true);
		if (APawn* P = PC->GetPawn()) { P->DisableInput(PC); }
	}
	StartPhase();
}

void AEAWBench::StartPhase()
{
	++Phase;
	Timer = 0.f;
	bMeasuring = false;
	bShot = false;
	Frames = 0;
	ProfileCount = 0;
	bProfiling = false;
	SumTris = SumDraws = 0;
	SumDelta = SumGame = SumRender = SumGPU = MaxDelta = 0;
	if (!Phases.IsValidIndex(Phase))
	{
		UE_LOG(LogTemp, Display, TEXT("EAWBench: fim"));
		FPlatformMisc::RequestExit(false);
		return;
	}
	const float D = Phases[Phase];
	IConsoleManager& CM = IConsoleManager::Get();
	if (IConsoleVariable* V = CM.FindConsoleVariable(TEXT("grass.Enable"))) { V->Set(D > 0.f ? 1 : 0); }
	if (IConsoleVariable* V = CM.FindConsoleVariable(TEXT("grass.DensityScale"))) { V->Set(FMath::Max(D, 0.f)); }
	if (GEngine) { GEngine->Exec(GetWorld(), TEXT("grass.FlushCache")); }
}

int32 AEAWBench::CountGrass() const
{
	int32 N = 0;
	for (TObjectIterator<UHierarchicalInstancedStaticMeshComponent> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && Cast<ALandscapeProxy>(It->GetOwner())) { N += It->GetInstanceCount(); }
	}
	return N;
}

void AEAWBench::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Phases.IsValidIndex(Phase)) { return; }
	Timer += DeltaSeconds;

	if (bProfiling)
	{
		// Depois da media: tempo real de GPU (sem a espera da trava de FPS do notebook na bateria). ProfileGPU escreve
		// "total GPU time" no log; 5 amostras, usar a mediana. Separado da media porque cada ProfileGPU trava o quadro.
		if (ProfileCount < 5 && Timer > 0.5f + ProfileCount * 0.6f)
		{
			++ProfileCount;
			UE_LOG(LogTemp, Display, TEXT("EAWBench: ProfileGPU densidade=%.2f"), Phases[Phase]);
			if (GEngine) { GEngine->Exec(GetWorld(), TEXT("ProfileGPU")); }
		}
		if (Timer > 4.f) { StartPhase(); }
		return;
	}

	if (!bMeasuring)
	{
		// Espera 8 s para a grama nascer (assincrono) e os shaders terminarem de compilar.
		const bool bCompiling = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
		if (Timer > 8.f && !bCompiling)
		{
			bMeasuring = true;
			Timer = 0.f;
		}
		return;
	}

	++Frames;
	SumDelta += DeltaSeconds;
	MaxDelta = FMath::Max<double>(MaxDelta, DeltaSeconds);
	SumGame += FPlatformTime::ToMilliseconds(GGameThreadTime);
	SumRender += FPlatformTime::ToMilliseconds(GRenderThreadTime);
	SumGPU += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	SumTris += GNumPrimitivesDrawnRHI[0];
	SumDraws += GNumDrawCallsRHI[0];

	if (!bShot && Timer > 4.f)
	{
		bShot = true;
		const FString File = FPaths::ProjectSavedDir() / TEXT("Testes") / FString::Printf(TEXT("Grama_%03d.png"), FMath::RoundToInt(Phases[Phase] * 100.f));
		FScreenshotRequest::RequestScreenshot(File, true, false);
	}

	if (Timer > 8.f && Frames > 0)
	{
		const double Ms = SumDelta * 1000.0 / Frames;
		UE_LOG(LogTemp, Display, TEXT("EAWBench: densidade=%.2f triangulos=%.2fM draws=%.0f fps=%.1f quadro=%.2fms jogo=%.2fms render=%.2fms gpu=%.2fms pior=%.1fms"),
			Phases[Phase], SumTris / Frames / 1e6, SumDraws / Frames, 1000.0 / Ms, Ms, SumGame / Frames, SumRender / Frames, SumGPU / Frames, MaxDelta * 1000.0);
		bProfiling = true;
		Timer = 0.f;
	}
}
