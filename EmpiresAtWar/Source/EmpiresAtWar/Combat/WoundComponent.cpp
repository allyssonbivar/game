#include "Combat/WoundComponent.h"
#include "Combat/BodyRegionLibrary.h"
#include "EmpiresAtWar.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UWoundComponent::UWoundComponent()
{
	PrimaryComponentTick.bCanEverTick = true;   // volta da vida (so no servidor)
	SetIsReplicatedByDefault(true);
}

void UWoundComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetOwner() && GetOwner()->HasAuthority())
	{
		GetOwner()->OnTakePointDamage.AddDynamic(this, &UWoundComponent::HandlePointDamage);
	}
}

void UWoundComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UWoundComponent, Life);
	DOREPLIFETIME(UWoundComponent, NonVitalWounds);
	DOREPLIFETIME(UWoundComponent, WoundedRegionBits);
	DOREPLIFETIME(UWoundComponent, LastRegion);
	DOREPLIFETIME(UWoundComponent, Health);
}

void UWoundComponent::HandlePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation,
	UPrimitiveComponent* FHitComponent, FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser)
{
	EBodyRegion Region = UBodyRegionLibrary::RegionFromBone(BoneName);
	if (Region == EBodyRegion::None)
	{
		Region = UBodyRegionLibrary::RegionFromComponent(FHitComponent);
	}
	if (Region == EBodyRegion::None)
	{
		Region = EBodyRegion::Torso;
	}
	ApplyImpact(Region, Damage);
}

EWoundLife UWoundComponent::ApplyImpact(EBodyRegion Region, float Damage)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return Life;
	}
	if (Life == EWoundLife::Dead || Damage <= 0.f || (!bUseHealthPool && Damage < MinWoundDamage))
	{
		return Life;
	}

	// Teste -EAWBotImortal: o bot registra o golpe mas nao fica ferido (para medir todas as direcoes de ataque).
	static const bool bBotImmortal = FParse::Param(FCommandLine::Get(), TEXT("EAWBotImortal"));
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (bBotImmortal && OwnerPawn && !OwnerPawn->IsPlayerControlled() && Life != EWoundLife::Incapacitated)   // na agonia o golpe final vale
	{
		UE_LOG(LogEAWCombat, Log, TEXT("%s ferido (imortal, teste): regiao=%d dano=%.1f"), *GetOwner()->GetName(), static_cast<int32>(Region), Damage);
		return Life;
	}

	const EWoundLife OldLife = Life;
	LastRegion = Region;

	if (bUseHealthPool && Life == EWoundLife::Incapacitated)
	{
		// agonizando: qualquer golpe ou tiro e o golpe final
		Health = 0.f; Life = EWoundLife::Dead; AgonyEndTime = -1.f;
		UE_LOG(LogEAWCombat, Log, TEXT("%s: golpe final na agonia (regiao=%d dano=%.1f)"), *GetOwner()->GetName(), static_cast<int32>(Region), Damage);
		OnWounded.Broadcast(Region, Damage, Life);
		OnRep_Life(OldLife);
		return Life;
	}
	if (bUseHealthPool)
	{
		// Vida como a referencia: tira da barra; zerou = morto. Bala de energia muito alta continua matando na hora.
		Health = Damage >= LethalEnergyThreshold ? 0.f : FMath::Max(0.f, Health - Damage);
		LastDamageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;   // pausa a volta da vida (4 s)
		WoundedRegionBits |= static_cast<uint8>(1u << static_cast<uint8>(Region));
		Life = Health <= 0.f ? EWoundLife::Dead : EWoundLife::Wounded;
		UE_LOG(LogEAWCombat, Log, TEXT("%s ferido: regiao=%d dano=%.1f vida=%.0f/%.0f estado=%d"),
			*GetOwner()->GetName(), static_cast<int32>(Region), Damage, Health, MaxHealth, static_cast<int32>(Life));
		OnWounded.Broadcast(Region, Damage, Life);
		if (Life != OldLife)
		{
			OnRep_Life(OldLife);
		}
		return Life;
	}

	const bool bVitalHit = UBodyRegionLibrary::IsVitalRegion(Region) && Damage >= VitalDamageThreshold;
	const bool bLethalEnergy = Damage >= LethalEnergyThreshold;

	if (bVitalHit || bLethalEnergy)
	{
		Life = EWoundLife::Dead;
	}
	else
	{
		NonVitalWounds++;
		WoundedRegionBits |= static_cast<uint8>(1u << static_cast<uint8>(Region));
		Life = (NonVitalWounds >= MaxNonVitalWounds) ? EWoundLife::Incapacitated : EWoundLife::Wounded;
	}

	UE_LOG(LogEAWCombat, Log, TEXT("%s ferido: regiao=%d dano=%.1f ferimentos=%d estado=%d"),
		*GetOwner()->GetName(), static_cast<int32>(Region), Damage, NonVitalWounds, static_cast<int32>(Life));

	OnWounded.Broadcast(Region, Damage, Life);
	if (Life != OldLife)
	{
		OnRep_Life(OldLife);
	}
	return Life;
}

void UWoundComponent::EnterAgony(float Seconds)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || Life == EWoundLife::Dead || Life == EWoundLife::Incapacitated)
	{
		return;
	}
	const EWoundLife OldLife = Life;
	Life = EWoundLife::Incapacitated;
	Health = FMath::Min(Health, 1.f);
	AgonyEndTime = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f) + Seconds;
	UE_LOG(LogEAWCombat, Log, TEXT("%s: agonizando (%.0f s)"), *GetOwner()->GetName(), Seconds);
	OnWounded.Broadcast(LastRegion, 0.f, Life);
	OnRep_Life(OldLife);
}

bool UWoundComponent::HasWound(EBodyRegion Region) const
{
	return (WoundedRegionBits & static_cast<uint8>(1u << static_cast<uint8>(Region))) != 0;
}

void UWoundComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	// fim da agonia: ninguem deu o golpe final
	if (Life == EWoundLife::Incapacitated && AgonyEndTime > 0.f && GetOwner() && GetOwner()->HasAuthority() && GetWorld()
		&& GetWorld()->GetTimeSeconds() >= AgonyEndTime)
	{
		const EWoundLife OldLife = Life;
		Life = EWoundLife::Dead; Health = 0.f; AgonyEndTime = -1.f;
		UE_LOG(LogEAWCombat, Log, TEXT("%s: morreu no fim da agonia"), *GetOwner()->GetName());
		OnWounded.Broadcast(LastRegion, 0.f, Life);
		OnRep_Life(OldLife);
		return;
	}
	if (!bUseHealthPool || !GetOwner() || !GetOwner()->HasAuthority() || Life != EWoundLife::Wounded || !GetWorld())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastDamageTime < HealthRegenDelay || Now < NextRegenTime)
	{
		return;
	}
	NextRegenTime = Now + HealthRegenInterval;
	Health = FMath::Min(MaxHealth, Health + HealthRegenAmount);
	if (Health >= MaxHealth)
	{
		const EWoundLife OldLife = Life;
		Life = EWoundLife::Healthy;
		WoundedRegionBits = 0;
		OnRep_Life(OldLife);
	}
}

void UWoundComponent::ResetWounds()
{
	Health = MaxHealth;
	const EWoundLife OldLife = Life;
	Life = EWoundLife::Healthy;
	NonVitalWounds = 0;
	WoundedRegionBits = 0;
	LastRegion = EBodyRegion::None;
	OnRep_Life(OldLife);
}

void UWoundComponent::OnRep_Life(EWoundLife OldLife)
{
	// Nos clientes, avisa quem estiver ouvindo (personagem, HUD) que o estado mudou.
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		OnWounded.Broadcast(LastRegion, 0.f, Life);
	}
}
