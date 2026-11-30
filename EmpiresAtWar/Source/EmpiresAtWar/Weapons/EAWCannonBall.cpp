#include "Weapons/EAWCannonBall.h"
#include "EAWCharacter.h"
#include "EmpiresAtWar.h"
#include "Combat/BodyRegionLibrary.h"
#include "Combat/WoundComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Effects/EAWSmokeFX.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

AEAWCannonBall::AEAWCannonBall()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	RootComponent = Ball;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Ball->SetStaticMesh(Sphere.Object);
	}
	Ball->SetRelativeScale3D(FVector(0.12f));   // esfera basica de 100 cm -> 12 cm (bala de 12 libras)
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InitialLifeSpan = 8.f;
}

AEAWCannonBall* AEAWCannonBall::Fire(UWorld* World, const FVector& Origin, const FVector& InVelocity)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEAWCannonBall* B = World->SpawnActor<AEAWCannonBall>(AEAWCannonBall::StaticClass(), FTransform(Origin), P);
	if (B)
	{
		B->Velocity = InVelocity;
		UE_LOG(LogEAWCombat, Log, TEXT("bala de canhao: saiu a %.0f m/s"), InVelocity.Size() / 100.f);
	}
	return B;
}

void AEAWCannonBall::Tick(float Dt)
{
	Super::Tick(Dt);
	Age += Dt;
	if (!HasAuthority() || bStopped)
	{
		return;
	}
	// Sub-passos curtos: a 390 m/s a bala anda ~6,5 m por quadro.
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Velocity.Size() * Dt / 50.f), 1, 64);
	const float H = Dt / Steps;
	for (int32 i = 0; i < Steps && !bStopped; ++i)
	{
		const FVector P0 = GetActorLocation();
		const FVector NewVel = Velocity + FVector(0.f, 0.f, -981.f) * H;
		const FVector P1 = P0 + (Velocity + NewVel) * 0.5f * H;
		Velocity = NewVel;
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_WorldStatic);
		Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
		Obj.AddObjectTypesToQuery(ECC_Pawn);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(EAWCannonBall), false, this);
		for (const TWeakObjectPtr<AActor>& A : AlreadyHit) { if (A.IsValid()) Q.AddIgnoredActor(A.Get()); }
		bool bMoved = false;
		for (int32 Try = 0; Try < 8; ++Try)
		{
			FHitResult Hit;
			if (!GetWorld()->SweepSingleByObjectType(Hit, P0, P1, FQuat::Identity, Obj, FCollisionShape::MakeSphere(6.f), Q))
			{
				break;
			}
			UPrimitiveComponent* C = Hit.GetComponent();
			AEAWCharacter* Soldier = Cast<AEAWCharacter>(Hit.GetActor());
			if (Soldier)
			{
				// so os corpos fisicos do esqueleto contam (a capsula de movimento e as hitboxes nao)
				if (C != Soldier->GetMesh() || Hit.BoneName == NAME_None)
				{
					Q.AddIgnoredComponent(C);
					continue;
				}
				const uint8 Kind = AEAWCharacter::GoreForBone(Hit.BoneName);
				const EBodyRegion Region = UBodyRegionLibrary::RegionFromBone(Hit.BoneName);
				UE_LOG(LogEAWCombat, Log, TEXT("bala de canhao acertou %s osso=%s resultado=%d a %.0f m/s"), *Soldier->GetName(),
					*Hit.BoneName.ToString(), (int32)Kind, Velocity.Size() / 100.f);
				if (Soldier->GetWounds() && Soldier->GetWounds()->CanFight())
				{
					if (Kind == AEAWCharacter::Gore_Sever) Soldier->GetWounds()->EnterAgony(10.f);   // membro arrancado: agoniza 10 s
					else Soldier->GetWounds()->ApplyImpact(Region == EBodyRegion::None ? EBodyRegion::Torso : Region, 9999.f);   // mata
				}
				Soldier->MulticastGore(Kind, Hit.BoneName, Hit.ImpactPoint, Velocity.GetSafeNormal(), Velocity.Size());
				AlreadyHit.Add(Soldier);
				Velocity *= 0.8f;   // atravessa e perde velocidade
				break;
			}
			if (C && C->IsA<USkeletalMeshComponent>())
			{
				Q.AddIgnoredComponent(C);   // corpos caidos e pecas soltas: passa
				continue;
			}
			// cenario: para no chao (ricochete fica para depois)
			SetActorLocation(Hit.Location);
			AEAWSmokeFX::Dust(GetWorld(), Hit.ImpactPoint, Hit.ImpactNormal);
			bStopped = true;
			bMoved = true;
			UE_LOG(LogEAWCombat, Log, TEXT("bala de canhao parou no cenario em %s"), *Hit.ImpactPoint.ToString());
			break;
		}
		if (!bMoved)
		{
			SetActorLocation(P1);
		}
	}
}
