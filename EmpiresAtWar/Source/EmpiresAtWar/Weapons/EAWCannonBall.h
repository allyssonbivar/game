#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EAWCannonBall.generated.h"

class UStaticMeshComponent;

/**
 * Bala de canhao de teste (fase 1 "grande impacto", 2026-11-30): esfera de 12 libras (12 cm, 5,88 kg) que sai de um cubo
 * (sem modelar canhao, pedido do usuario). O servidor move a bala (gravidade, sem arrasto - o voo de teste e curto) e
 * varre uma esfera de 6 cm a cada passo; ao acertar um soldado decide pelo osso atingido (AEAWCharacter::GoreForBone):
 * cabeca/pescoco esfacela, tronco/quadril parte o corpo, membro e arrancado. A bala atravessa e segue com menos velocidade.
 * Ricochete, equipe do canhao e os niveis proximo/distante ficam fora desta fase.
 */
UCLASS()
class EMPIRESATWAR_API AEAWCannonBall : public AActor
{
	GENERATED_BODY()

public:
	AEAWCannonBall();
	virtual void Tick(float DeltaSeconds) override;

	/** Servidor: cria a bala em Origin com velocidade Velocity (cm/s). */
	static AEAWCannonBall* Fire(UWorld* World, const FVector& Origin, const FVector& Velocity);

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Ball;
	FVector Velocity = FVector::ZeroVector;

private:
	TArray<TWeakObjectPtr<AActor>> AlreadyHit;
	float Age = 0.f;
	bool bStopped = false;
};
