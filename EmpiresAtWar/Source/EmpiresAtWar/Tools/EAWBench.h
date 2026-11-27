#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EAWBench.generated.h"

/**
 * Medicao do peso da grama (-EAWBench=0,0.25,0.5,1). Para cada densidade (0 = grama desligada):
 * troca grass.DensityScale, espera a grama nascer e os shaders compilarem, mede 8 s (FPS, ms do quadro, jogo, render, GPU),
 * tira uma captura em Saved\Testes\ e escreve "EAWBench:" no log. No fim fecha o jogo.
 */
UCLASS()
class EMPIRESATWAR_API AEAWBench : public AActor
{
	GENERATED_BODY()

public:
	AEAWBench();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void StartPhase();
	int32 CountGrass() const;

	TArray<float> Phases;
	int32 Phase = -1;
	float Timer = 0.f;
	bool bMeasuring = false;
	bool bShot = false;
	bool bProfiling = false;
	int32 Frames = 0;
	int32 ProfileCount = 0;
	double SumDelta = 0, SumGame = 0, SumRender = 0, SumGPU = 0, MaxDelta = 0, SumTris = 0, SumDraws = 0;
};
