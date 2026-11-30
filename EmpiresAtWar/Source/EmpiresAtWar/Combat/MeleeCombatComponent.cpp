#include "Combat/MeleeCombatComponent.h"
#include "Combat/MeleeWeaponData.h"
#include "Combat/WoundComponent.h"
#include "Combat/BodyRegionLibrary.h"
#include "EAWCharacter.h"
#include "EmpiresAtWar.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"

namespace
{
	FMeleePose LerpPose(const FMeleePose& A, const FMeleePose& B, float T)
	{
		FMeleePose Out;
		Out.Offset = FMath::Lerp(A.Offset, B.Offset, T);
		Out.Rotation = FQuat::Slerp(A.Rotation.Quaternion(), B.Rotation.Quaternion(), T).Rotator();
		return Out;
	}

	const FMeleePose IncapacitatedPose(FVector(-5.f, 5.f, -35.f), FRotator(-70.f, 10.f, 0.f));
}

UMeleeCombatComponent::UMeleeCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UMeleeCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	Stamina = MaxStamina;
	LastPose = GetConfig().GuardPose;
	TransitionFromPose = LastPose;

	// O personagem atualiza a mira antes de movermos a arma.
	if (GetOwner())
	{
		AddTickPrerequisiteActor(GetOwner());
	}
}

void UMeleeCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMeleeCombatComponent, Rep);
	DOREPLIFETIME(UMeleeCombatComponent, Stamina);
	DOREPLIFETIME(UMeleeCombatComponent, SpecialReadyTime);
}

const FMeleeWeaponConfig& UMeleeCombatComponent::GetConfig() const
{
	return WeaponData ? WeaponData->Config : DefaultConfig;
}

void UMeleeCombatComponent::SetWeaponPivot(USceneComponent* InPivot)
{
	WeaponPivot = InPivot;
	PivotBaseLocation = InPivot ? InPivot->GetRelativeLocation() : FVector::ZeroVector;
}

void UMeleeCombatComponent::SetAnimatedWeapon(USkeletalMeshComponent* InMesh)
{
	AnimMesh = InMesh;
}

float UMeleeCombatComponent::Now() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		return GameState->GetServerWorldTimeSeconds();
	}
	return World->GetTimeSeconds();
}

UWoundComponent* UMeleeCombatComponent::GetWounds() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UWoundComponent>() : nullptr;
}

float UMeleeCombatComponent::TimeMultiplier() const
{
	const UWoundComponent* Wounds = GetWounds();
	return Wounds ? Wounds->GetAttackTimeMultiplier() : 1.f;
}

float UMeleeCombatComponent::GetStateAlpha() const
{
	if (Rep.Duration <= KINDA_SMALL_NUMBER)
	{
		return 1.f;
	}
	return FMath::Clamp((Now() - Rep.StartTime) / Rep.Duration, 0.f, 1.f);
}

bool UMeleeCombatComponent::HasRiposte() const
{
	return Now() <= RiposteUntil;
}

float UMeleeCombatComponent::GetTimeToRelease() const
{
	if (Rep.State != EMeleeState::Windup)
	{
		return -1.f;
	}
	return FMath::Max(0.f, Rep.StartTime + Rep.Duration - Now());
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void UMeleeCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const bool bAuthority = Owner->HasAuthority();

	if (bAuthority)
	{
		// Vigor como a referencia (AOCPawn.RegenStamina/ConsumeStamina): volta so em guarda (nao golpeando, defendendo nem
		// esquivando); qualquer gasto pausa 1,5 s; zerado, pausa 3 s.
		const bool bAtRest = Rep.State == EMeleeState::Idle && !bOwnerSprinting;
		const float Pause = Stamina <= 0.f ? 3.f : StaminaRegenDelay;
		if (Stamina < MaxStamina && bAtRest && Now() - LastStaminaSpendTime >= Pause)
		{
			const UWoundComponent* Wounds = GetWounds();
			const float RegenMult = Wounds ? Wounds->GetStaminaRegenMultiplier() : 1.f;
			Stamina = FMath::Min(MaxStamina, Stamina + StaminaRegenPerSecond * RegenMult * DeltaTime);
		}

		if (Rep.Duration > 0.f && Now() >= Rep.StartTime + Rep.Duration)
		{
			OnStateFinished();
		}
	}

	UpdateWeaponPose();

	if (bAuthority && Rep.State == EMeleeState::Release)
	{
		TraceBlade();
	}
}

// ---------------------------------------------------------------------------
// Comandos do dono
// ---------------------------------------------------------------------------

void UMeleeCombatComponent::RequestAttack(EAttackDirection Direction)
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		HandleAttack(Direction);
	}
	else
	{
		ServerAttack(Direction);
	}
}

void UMeleeCombatComponent::RequestSlash()
{
	const EAttackDirection Direction = bNextSlashLeft ? EAttackDirection::SlashLeft : EAttackDirection::SlashRight;
	bNextSlashLeft = !bNextSlashLeft;
	RequestAttack(Direction);
}

void UMeleeCombatComponent::RequestParry()
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		HandleParry();
	}
	else
	{
		ServerParry();
	}
}

void UMeleeCombatComponent::RequestFeint()
{
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		HandleFeint();
	}
	else
	{
		ServerFeint();
	}
}

// ---------------------------------------------------------------------------
// Golpe especial (segurar o ataque 3 s + W)
// ---------------------------------------------------------------------------

float UMeleeCombatComponent::GetChargeAlpha() const
{
	if (!IsCharging())
	{
		return 0.f;
	}
	return FMath::Clamp((Now() - Rep.StartTime) / FMath::Max(0.1f, GetConfig().ChargeTime), 0.f, 1.f);
}

void UMeleeCombatComponent::RequestChargeStart()
{
	if (GetOwner() && GetOwner()->HasAuthority()) HandleChargeStart(); else ServerChargeStart();
}

void UMeleeCombatComponent::RequestChargeRelease(bool bFire, EAttackDirection Fallback)
{
	if (GetOwner() && GetOwner()->HasAuthority()) HandleChargeRelease(bFire, Fallback); else ServerChargeRelease(bFire, Fallback);
}

void UMeleeCombatComponent::RequestBlockHold(bool bHold)
{
	if (GetOwner() && GetOwner()->HasAuthority()) { HandleBlockHold(bHold); }
	else { ServerBlockHold(bHold); }
}
bool UMeleeCombatComponent::ServerBlockHold_Validate(bool bHold) { return true; }
void UMeleeCombatComponent::ServerBlockHold_Implementation(bool bHold) { HandleBlockHold(bHold); }
void UMeleeCombatComponent::HandleBlockHold(bool bHold)
{
	bBlockHeld = bHold;
	if (!bHold && Rep.State == EMeleeState::Block)
	{
		EnterState(EMeleeState::ParryRecovery, Rep.Direction, 0.2f);   // soltou: abaixa a guarda
	}
}

bool UMeleeCombatComponent::ServerChargeStart_Validate() { return true; }
void UMeleeCombatComponent::ServerChargeStart_Implementation() { HandleChargeStart(); }
bool UMeleeCombatComponent::ServerChargeRelease_Validate(bool bFire, EAttackDirection Fallback) { return true; }
void UMeleeCombatComponent::ServerChargeRelease_Implementation(bool bFire, EAttackDirection Fallback) { HandleChargeRelease(bFire, Fallback); }

void UMeleeCombatComponent::HandleChargeStart()
{
	const UWoundComponent* Wounds = GetWounds();
	const FMeleeAttackSpec* Spec = GetConfig().Attacks.Find(EAttackDirection::Special);
	if (!Spec || (Wounds && !Wounds->CanFight()) || Stamina < Spec->StaminaCost)
	{
		return;
	}
	if (Rep.State != EMeleeState::Idle && Rep.State != EMeleeState::Recovery)
	{
		return;
	}
	if (GetSpecialCooldownLeft() > 0.f)
	{
		UE_LOG(LogEAWCombat, Log, TEXT("%s: golpe especial em recarga (%.0f s)"), GetOwner() ? *GetOwner()->GetName() : TEXT("?"), GetSpecialCooldownLeft());
		return;
	}
	bComboQueued = false;
	bChargeFromCombo = Rep.State == EMeleeState::Recovery;
	ChargeComboStep = Rep.ComboStep;
	Rep.ComboStep = 0;
	// A carga fica em Windup ate o dono soltar (limite de 20 s, depois desiste sozinho).
	EnterState(EMeleeState::Windup, EAttackDirection::Special, 20.f);
}

float UMeleeCombatComponent::GetSpecialCooldownLeft() const
{
	return FMath::Max(0.f, SpecialReadyTime - Now());
}

void UMeleeCombatComponent::HandleChargeRelease(bool bFire, EAttackDirection Fallback)
{
	if (!IsCharging())
	{
		return;
	}
	const FMeleeWeaponConfig& Config = GetConfig();
	const FMeleeAttackSpec* Spec = Config.Attacks.Find(EAttackDirection::Special);
	// Folga de 0,15 s para o atraso da rede.
	if (bFire && Spec && Now() - Rep.StartTime >= Config.ChargeTime - 0.15f && SpendStamina(Spec->StaminaCost))
	{
		EnterState(EMeleeState::Release, EAttackDirection::Special, Spec->Release * TimeMultiplier());
		SpecialReadyTime = Now() + SpecialCooldown;   // so volta depois de 1 minuto
		UE_LOG(LogEAWCombat, Log, TEXT("%s: GOLPE ESPECIAL"), GetOwner() ? *GetOwner()->GetName() : TEXT("?"));
		return;
	}
	// Soltou antes da hora (ou sem W): vira o golpe normal.
	EnterState(EMeleeState::Idle, Rep.Direction, 0.f);
	if (Fallback != EAttackDirection::Special)
	{
		// Clique rapido no meio do combo (andando para a frente a carga comeca sozinha): continua o combo.
		if (bChargeFromCombo) { StartComboAttack(Fallback, ChargeComboStep); }
		else { HandleAttack(Fallback); }
	}
	bChargeFromCombo = false;
}

void UMeleeCombatComponent::StartComboAttack(EAttackDirection Direction, uint8 PrevStep)
{
	const FMeleeWeaponConfig& Config = GetConfig();
	// Chute, golpe correndo/de salto e especial nao fazem parte do combo de cliques.
	if (Direction == EAttackDirection::Kick || Direction == EAttackDirection::Sprint || Direction == EAttackDirection::Jump
		|| Direction == EAttackDirection::Special)
	{
		const FMeleeAttackSpec* Spec = Config.Attacks.Find(Direction);
		Rep.ComboStep = 0;
		ComboSameCount = 1;
		if (Spec) { StartWindup(Direction, Spec->Windup); }
		return;
	}
	// Sequencia como a referencia: cada golpe encadeado e o passo seguinte (ate MaxComboCount), sem golpe final forcado.
	const uint8 Step = PrevStep + 1;
	const EAttackDirection Dir = Direction;
	// Melhor que a referencia (2026-11-30): la o corte da esquerda e o da direita contam como o mesmo golpe (no maximo 3
	// seguidos) e o botao esquerdo, que alterna os dois, travava no 4o clique. Aqui contam como golpes diferentes: a
	// sequencia no botao esquerdo vai ate o maximo da sequencia (10) ou ate acabar o vigor. O de cima repetido segue limitado a 3.
	auto Kind = [](EAttackDirection D) { return D; };
	ComboSameCount = Kind(Dir) == Kind(Rep.Direction) ? ComboSameCount + 1 : 1;
	const FMeleeAttackSpec* Spec = Config.Attacks.Find(Dir);
	if (!Spec)
	{
		return;
	}
	Rep.ComboStep = Step;
	float Windup = Step == 0 ? Spec->Windup : Spec->ComboWindup;
	if (Step >= 1 && ComboWindupFromAnim)
	{
		const float FromAnim = ComboWindupFromAnim(Dir, Step);
		if (FromAnim > 0.f)
		{
			Windup = FromAnim;   // progresso da sequencia: o tempo da transicao entre os dois golpes
		}
	}
	UE_LOG(LogEAWCombat, Log, TEXT("%s combo passo %d (mesmo golpe %dx) vigor=%.0f preparacao=%.2f s"), GetOwner() ? *GetOwner()->GetName() : TEXT("?"),
		Step + 1, ComboSameCount, Stamina, Windup);
	StartWindup(Dir, Windup);
}

bool UMeleeCombatComponent::ServerAttack_Validate(EAttackDirection Direction) { return true; }
void UMeleeCombatComponent::ServerAttack_Implementation(EAttackDirection Direction) { HandleAttack(Direction); }

bool UMeleeCombatComponent::ServerParry_Validate() { return true; }
void UMeleeCombatComponent::ServerParry_Implementation() { HandleParry(); }

bool UMeleeCombatComponent::ServerFeint_Validate() { return true; }
void UMeleeCombatComponent::ServerFeint_Implementation() { HandleFeint(); }

// ---------------------------------------------------------------------------
// Logica do servidor
// ---------------------------------------------------------------------------

bool UMeleeCombatComponent::CanChainCombo(EAttackDirection Direction) const
{
	const FMeleeWeaponConfig& Config = GetConfig();
	// Melhor que a referencia (2026-11-30): la o corte da esquerda e o da direita contam como o mesmo golpe (no maximo 3
	// seguidos) e o botao esquerdo, que alterna os dois, travava no 4o clique. Aqui contam como golpes diferentes: a
	// sequencia no botao esquerdo vai ate o maximo da sequencia (10) ou ate acabar o vigor. O de cima repetido segue limitado a 3.
	auto Kind = [](EAttackDirection D) { return D; };
	if (Direction == EAttackDirection::Kick || Direction == EAttackDirection::Sprint || Direction == EAttackDirection::Jump
		|| Direction == EAttackDirection::Special)
	{
		return true;   // nao fazem parte da sequencia (comecam do zero)
	}
	if (Rep.ComboStep + 1 >= Config.MaxComboCount) return false;                                    // maximo de golpes
	if (Kind(Direction) == Kind(Rep.Direction) && ComboSameCount >= Config.MaxIdenticalCombo) return false;   // mesmo golpe 3x
	if (Direction == EAttackDirection::Stab && Rep.Direction == EAttackDirection::Stab) return false;  // estocada nao encadeia estocada
	return Stamina >= Config.ComboStaminaRequired;                                                     // vigor para mais um
}

void UMeleeCombatComponent::DrainStamina(float Amount)
{
	Stamina = FMath::Max(0.f, Stamina - Amount);
	LastStaminaSpendTime = Now();
}

bool UMeleeCombatComponent::SpendStamina(float Amount)
{
	if (Stamina < Amount)
	{
		return false;
	}
	Stamina -= Amount;
	LastStaminaSpendTime = Now();
	return true;
}

void UMeleeCombatComponent::HandleAttack(EAttackDirection Direction)
{
	const UWoundComponent* Wounds = GetWounds();
	if (Wounds && !Wounds->CanFight())
	{
		return;
	}

	const FMeleeWeaponConfig& Config = GetConfig();
	const FMeleeAttackSpec* Spec = Config.Attacks.Find(Direction);
	if (!Spec)
	{
		return;
	}

	switch (Rep.State)
	{
	case EMeleeState::Block:
		Rep.ComboStep = 0;
		ComboSameCount = 1;
		StartWindup(Direction, Spec->Windup);
		break;

	case EMeleeState::Idle:
		Rep.ComboStep = 0;
		ComboSameCount = 1;
		if (HasRiposte())
		{
			RiposteUntil = -1.f;
			StartWindup(Direction, Spec->RiposteWindup);
		}
		else
		{
			StartWindup(Direction, Spec->Windup);
		}
		break;

	case EMeleeState::Windup:
		// "Morph": trocar de golpe no meio da preparacao custa como uma finta.
		if (Direction != Rep.Direction && GetStateAlpha() <= Config.FeintLatestAlpha && SpendStamina(Config.FeintStaminaCost))
		{
			StartWindup(Direction, Spec->Windup);
		}
		break;

	case EMeleeState::Release:
		if (GetStateAlpha() >= Config.ComboQueueFromReleaseAlpha)
		{
			bComboQueued = true;
			QueuedDirection = Direction;
		}
		break;

	case EMeleeState::Recovery:
		if (CanChainCombo(Direction))
		{
			StartComboAttack(Direction, Rep.ComboStep);
		}
		else
		{
			bFreshQueued = true;   // sai como golpe novo no fim da volta
			QueuedDirection = Direction;
		}
		break;

	default:
		break;
	}
}

void UMeleeCombatComponent::HandleParry()
{
	const UWoundComponent* Wounds = GetWounds();
	if (Wounds && !Wounds->CanFight())
	{
		return;
	}

	const FMeleeWeaponConfig& Config = GetConfig();
	// Braco ferido encurta a janela de defesa.
	const float Window = Config.ParryWindow / TimeMultiplier();

	switch (Rep.State)
	{
	case EMeleeState::Idle:
	case EMeleeState::Recovery:
		bComboQueued = false;
		EnterState(EMeleeState::Parry, Rep.Direction, Window);
		break;

	case EMeleeState::Windup:
		// Finta para parry.
		if (GetStateAlpha() <= Config.FeintLatestAlpha && SpendStamina(Config.FeintStaminaCost))
		{
			EnterState(EMeleeState::Parry, Rep.Direction, Window);
		}
		break;

	default:
		break;
	}
}

void UMeleeCombatComponent::HandleFeint()
{
	const FMeleeWeaponConfig& Config = GetConfig();
	if (Rep.State == EMeleeState::Windup && GetStateAlpha() <= Config.FeintLatestAlpha && SpendStamina(Config.FeintStaminaCost))
	{
		EnterState(EMeleeState::Feint, Rep.Direction, Config.FeintRecovery);
	}
}

void UMeleeCombatComponent::StartWindup(EAttackDirection Direction, float WindupTime)
{
	const FMeleeAttackSpec* Spec = GetConfig().Attacks.Find(Direction);
	if (!Spec || !SpendStamina(Spec->StaminaCost))
	{
		EnterState(EMeleeState::Idle, Direction, 0.f);
		return;
	}
	bComboQueued = false;
	EnterState(EMeleeState::Windup, Direction, WindupTime * TimeMultiplier());
}

uint8 UMeleeCombatComponent::SideOf(const AActor* Defender, const AActor* Attacker)
{
	if (!Defender || !Attacker) return EAWLado::Frente;
	const FVector To = (Attacker->GetActorLocation() - Defender->GetActorLocation()).GetSafeNormal2D();
	const float F = FVector::DotProduct(To, Defender->GetActorForwardVector());
	const float R = FVector::DotProduct(To, Defender->GetActorRightVector());
	if (FMath::Abs(F) >= FMath::Abs(R)) return F >= 0.f ? EAWLado::Frente : EAWLado::Tras;
	return R >= 0.f ? EAWLado::Dir : EAWLado::Esq;
}

uint8 UMeleeCombatComponent::ImpactDirOf(EAttackDirection AttackDir, bool bMusketAttacker)
{
	// De frente um para o outro: o corte que vem da direita de quem ataca bate na esquerda de quem defende.
	switch (AttackDir)
	{
	case EAttackDirection::SlashLeft:  return bMusketAttacker ? EAWLado::Estocada : EAWLado::ImpEsq;
	case EAttackDirection::SlashRight: return bMusketAttacker ? EAWLado::Estocada : EAWLado::ImpDir;
	case EAttackDirection::Overhead:   return bMusketAttacker ? EAWLado::Estocada : EAWLado::Alta;
	case EAttackDirection::Stab:       return bMusketAttacker ? EAWLado::ImpDir : EAWLado::Estocada;
	case EAttackDirection::Special:    return EAWLado::Estocada;
	default:                           return EAWLado::Alta;   // correndo, salto
	}
}

void UMeleeCombatComponent::RequestDodge(uint8 Dir)
{
	if (GetOwner() && GetOwner()->HasAuthority()) HandleDodge(Dir); else ServerDodge(Dir);
}
bool UMeleeCombatComponent::ServerDodge_Validate(uint8 Dir) { return Dir < 4; }
void UMeleeCombatComponent::ServerDodge_Implementation(uint8 Dir) { HandleDodge(Dir); }
void UMeleeCombatComponent::HandleDodge(uint8 Dir)
{
	const UWoundComponent* Wounds = GetWounds();
	if ((Wounds && !Wounds->CanFight()) || Now() < DodgeReadyTime)
	{
		return;
	}
	const EMeleeState S = Rep.State;
	if (S != EMeleeState::Idle && S != EMeleeState::Recovery && S != EMeleeState::Block && S != EMeleeState::ParryRecovery)
	{
		return;
	}
	if (!SpendStamina(DodgeStaminaCost))
	{
		return;
	}
	bComboQueued = false;
	bBlockHeld = false;
	DodgeReadyTime = Now() + DodgeTime + 0.35f;
	EnterState(EMeleeState::Dodge, Rep.Direction, DodgeTime * TimeMultiplier(), EMeleeReaction::Dodge, Dir);
}

void UMeleeCombatComponent::EnterState(EMeleeState NewState, EAttackDirection Direction, float Duration, EMeleeReaction Reaction, uint8 ReactDir)
{
	Rep.Reaction = Reaction;
	Rep.ReactDir = ReactDir;
	if (NewState != EMeleeState::Windup && NewState != EMeleeState::Release && NewState != EMeleeState::Recovery)
	{
		Rep.ComboStep = 0;   // guarda, defesa, finta, atordoado: o combo acaba
	}
	Rep.State = NewState;
	Rep.Direction = Direction;
	Rep.StartTime = Now();
	Rep.Duration = Duration;
	Rep.Serial++;

	TransitionFromPose = LastPose;

	if (NewState == EMeleeState::Release)
	{
		HitThisSwing.Reset();
		PrevBladePoints.Reset();
	}

	OnStateChanged.Broadcast(NewState, Direction);

	if (GetOwner())
	{
		UE_LOG(LogEAWCombat, Verbose, TEXT("%s estado=%d direcao=%d duracao=%.2f stamina=%.0f"), *GetOwner()->GetName(),
			static_cast<int32>(NewState), static_cast<int32>(Direction), Duration, Stamina);
		GetOwner()->ForceNetUpdate();
	}
}

void UMeleeCombatComponent::OnStateFinished()
{
	const FMeleeWeaponConfig& Config = GetConfig();
	const FMeleeAttackSpec* Spec = Config.Attacks.Find(Rep.Direction);
	const float Mult = TimeMultiplier();

	switch (Rep.State)
	{
	case EMeleeState::Windup:
		if (Rep.Direction == EAttackDirection::Special)
		{
			EnterState(EMeleeState::Idle, Rep.Direction, 0.f);   // segurou a carga tempo demais: desiste
			break;
		}
		EnterState(EMeleeState::Release, Rep.Direction, Spec ? Spec->Release * Mult : 0.3f);
		break;

	case EMeleeState::Release:
		// Errou o golpe: perde vigor (regra da referencia). Golpes da sequencia: os normais (cortes, de cima, estocada).
		if (HitThisSwing.Num() == 0 && (Rep.Direction == EAttackDirection::SlashLeft || Rep.Direction == EAttackDirection::SlashRight
			|| Rep.Direction == EAttackDirection::Overhead || Rep.Direction == EAttackDirection::Stab))
		{
			Stamina = FMath::Max(0.f, Stamina - Config.MissStaminaPenalty);
			LastStaminaSpendTime = Now();
		}
		if (bComboQueued && CanChainCombo(QueuedDirection))
		{
			StartComboAttack(QueuedDirection, Rep.ComboStep);
		}
		else
		{
			bFreshQueued = bComboQueued;   // clicou mas nao pode encadear: guarda para depois da volta
			bComboQueued = false;
			EnterState(EMeleeState::Recovery, Rep.Direction, Spec ? Spec->Recovery * Mult : 0.5f);
		}
		break;

	case EMeleeState::Parry:
		// Ainda segurando o botao: continua defendendo (andando devagar) ate soltar.
		if (bBlockHeld && Config.bAllowHeldBlock) { EnterState(EMeleeState::Block, Rep.Direction, 0.f); }   // referencia: nao segura
		else { EnterState(EMeleeState::ParryRecovery, Rep.Direction, Config.ParryRecovery); }
		break;

	case EMeleeState::Recovery:
		if (bFreshQueued)
		{
			bFreshQueued = false;
			const FMeleeAttackSpec* Q = Config.Attacks.Find(QueuedDirection);
			const UWoundComponent* W = GetWounds();
			if (Q && (!W || W->CanFight()))
			{
				Rep.ComboStep = 0;
				ComboSameCount = 1;
				StartWindup(QueuedDirection, Q->Windup);
				break;
			}
		}
		EnterState(EMeleeState::Idle, Rep.Direction, 0.f);
		break;
	case EMeleeState::ParryRecovery:
	case EMeleeState::Feint:
	case EMeleeState::Stunned:
	case EMeleeState::Dodge:
		bFreshQueued = false;
		EnterState(EMeleeState::Idle, Rep.Direction, 0.f);
		break;

	default:
		break;
	}
}

void UMeleeCombatComponent::ForceIncapacitated()
{
	bComboQueued = false;
	bFreshQueued = false;
	EnterState(EMeleeState::Incapacitated, Rep.Direction, 0.f);
}

void UMeleeCombatComponent::ResetCombat()
{
	bComboQueued = false;
	bFreshQueued = false;
	RiposteUntil = -1.f;
	Stamina = MaxStamina;
	EnterState(EMeleeState::Idle, Rep.Direction, 0.f);
}

bool UMeleeCombatComponent::IsFacing(const AActor* Defender, const AActor* Attacker, float HalfAngleDeg) const
{
	if (!Defender || !Attacker)
	{
		return false;
	}
	const FVector ToAttacker = (Attacker->GetActorLocation() - Defender->GetActorLocation()).GetSafeNormal2D();
	const FVector Forward = Defender->GetActorForwardVector().GetSafeNormal2D();
	return FVector::DotProduct(Forward, ToAttacker) >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
}

void UMeleeCombatComponent::GetBladePoints(TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	const FMeleeWeaponConfig& Config = GetConfig();
	const int32 Samples = FMath::Clamp(Config.BladeSamples, 2, 12);

	// Modo animado: a lamina vai do inicio da lamina (perto da guarda) ate o osso da ponta.
	if (AnimMesh && AnimMesh->DoesSocketExist(GripSocket) && AnimMesh->DoesSocketExist(TipSocket))
	{
		const FVector Grip = AnimMesh->GetSocketLocation(GripSocket);
		const FVector Dir = (AnimMesh->GetSocketLocation(TipSocket) - Grip).GetSafeNormal();
		const FVector Start = Grip + Dir * AnimBladeStart;
		const FVector Tip = AnimBladeLength > 0.f ? Start + Dir * AnimBladeLength : AnimMesh->GetSocketLocation(TipSocket);
		for (int32 i = 0; i < Samples; ++i)
		{
			OutPoints.Add(FMath::Lerp(Start, Tip, static_cast<float>(i) / static_cast<float>(Samples - 1)));
		}
		return;
	}

	if (!WeaponPivot)
	{
		return;
	}
	const FTransform& PivotTransform = WeaponPivot->GetComponentTransform();
	for (int32 i = 0; i < Samples; ++i)
	{
		const float T = static_cast<float>(i) / static_cast<float>(Samples - 1);
		const FVector Local(Config.BladeStart + T * Config.BladeLength, 0.f, 0.f);
		OutPoints.Add(PivotTransform.TransformPosition(Local));
	}
}

void UMeleeCombatComponent::TraceBlade()
{
	TArray<FVector> Points;
	GetBladePoints(Points);
	if (Points.Num() == 0)
	{
		return;
	}
	// Teste -EAWDiagLamina: onde esta a linha de dano (comeco e ponta) em relacao ao soldado, e onde esta o outro.
	static const bool bDiagBlade = FParse::Param(FCommandLine::Get(), TEXT("EAWDiagLamina"));
	if (bDiagBlade && GetOwner())
	{
		const FTransform OT = GetOwner()->GetActorTransform();
		FVector Other = FVector::ZeroVector;
		for (TActorIterator<APawn> It(GetWorld()); It; ++It) if (*It != GetOwner()) Other = OT.InverseTransformPosition(It->GetActorLocation());
		auto B = [&](const TCHAR* N) { return AnimMesh ? OT.InverseTransformPosition(AnimMesh->GetSocketLocation(N)).ToCompactString() : FString(); };
		UE_LOG(LogEAWCombat, Log, TEXT("DIAG lamina dir=%d estado=%d base=%s ponta=%s outro=%s pelve=%s mao=%s malha=%s giro_malha=%.0f (frente,lado,cima)"), (int32)Rep.Direction, (int32)Rep.State,
			*OT.InverseTransformPosition(Points[0]).ToCompactString(), *OT.InverseTransformPosition(Points.Last()).ToCompactString(), *Other.ToCompactString(),
			*B(TEXT("pelvis")), *B(TEXT("hand_r")), AnimMesh ? *OT.InverseTransformPosition(AnimMesh->GetComponentLocation()).ToCompactString() : TEXT(""),
			AnimMesh ? (AnimMesh->GetComponentRotation() - OT.Rotator()).GetNormalized().Yaw : 0.f);
	}

	if (PrevBladePoints.Num() == Points.Num())
	{
		const FMeleeWeaponConfig& Config = GetConfig();
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MeleeBladeTrace), false, GetOwner());
		const FCollisionShape Shape = FCollisionShape::MakeSphere(Config.BladeRadius);

		for (int32 i = 0; i < Points.Num(); ++i)
		{
			TArray<FHitResult> Hits;
			GetWorld()->SweepMultiByChannel(Hits, PrevBladePoints[i], Points[i], FQuat::Identity, ECC_Melee, Shape, Params);

			if (bDebugDraw)
			{
				DrawDebugLine(GetWorld(), PrevBladePoints[i], Points[i], FColor::Orange, false, 1.0f, 0, 0.5f);
			}

			for (const FHitResult& Hit : Hits)
			{
				UE_LOG(LogEAWCombat, VeryVerbose, TEXT("%s lamina tocou %s (%s)"), *GetOwner()->GetName(),
					Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("?"), Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("?"));
				ResolveHit(Hit);
				if (Rep.State != EMeleeState::Release)
				{
					return; // golpe defendido: para de rastrear
				}
			}
		}
	}

	if (PrevBladePoints.Num() == 0 && UE_LOG_ACTIVE(LogEAWCombat, VeryVerbose))
	{
		const FVector OwnerLoc = GetOwner()->GetActorLocation();
		UE_LOG(LogEAWCombat, VeryVerbose, TEXT("%s lamina: base=%s ponta=%s (relativo ao dono)"), *GetOwner()->GetName(),
			*(Points[0] - OwnerLoc).ToCompactString(), *(Points.Last() - OwnerLoc).ToCompactString());
	}

	PrevBladePoints = Points;

	// Golpe final (2026-11-30): a lamina passa alto demais para um corpo deitado. No meio do golpe, se ha um soldado
	// agonizando a ate 2 m na frente (cone de 60 graus), o golpe acerta o peito dele.
	if (GetOwner()->HasAuthority() && HitThisSwing.Num() == 0 && GetStateAlpha() >= 0.4f && Rep.Direction != EAttackDirection::Kick)
	{
		const FVector O = GetOwner()->GetActorLocation(), F = GetOwner()->GetActorForwardVector();
		for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
		{
			AEAWCharacter* C = *It;
			if (C == GetOwner() || !C->GetWounds() || !C->GetWounds()->IsAgonizing()) continue;
			const FVector P = C->GetMesh()->GetSocketLocation(TEXT("spine_02"));
			const FVector D = P - O;
			// ate 2 m num cone de 60 graus; colado no corpo (ate 80 cm, ele caiu aos pes do atacante) vale de qualquer lado
			if (D.Size2D() > 200.f || (D.Size2D() > 80.f && FVector::DotProduct(D.GetSafeNormal2D(), F) < 0.5f)) continue;
			FHitResult H;
			H.Actor = C; H.Component = C->GetMesh(); H.BoneName = TEXT("spine_02");
			H.ImpactPoint = H.Location = P; H.TraceStart = O; H.TraceEnd = P; H.bBlockingHit = true;
			ResolveHit(H);
			break;
		}
	}
}

void UMeleeCombatComponent::ResolveHit(const FHitResult& Hit)
{
	AActor* Owner = GetOwner();
	AActor* Victim = Hit.GetActor();
	if (!Owner || !Victim || Victim == Owner || HitThisSwing.Contains(Victim))
	{
		return;
	}
	HitThisSwing.Add(Victim);

	const FMeleeWeaponConfig& Config = GetConfig();
	const FMeleeAttackSpec* Spec = Config.Attacks.Find(Rep.Direction);
	UMeleeCombatComponent* VictimCombat = Victim->FindComponentByClass<UMeleeCombatComponent>();
	const bool bMusketAttacker = Config.WeaponName == TEXT("Mosquete");

	// Esquiva: no comeco do passo o golpe passa direto (o golpe segue e pode pegar outro).
	if (VictimCombat && VictimCombat->Rep.State == EMeleeState::Dodge && VictimCombat->GetStateAlpha() < DodgeInvulnerableAlpha)
	{
		UE_LOG(LogEAWCombat, Log, TEXT("%s esquivou do golpe de %s"), *Victim->GetName(), *Owner->GetName());
		return;
	}

	// Chute: nao fere. Atravessa a defesa (quem defende perde a guarda), gasta stamina, atordoa e empurra.
	// Quem esta no meio do proprio golpe (Release) so e empurrado (o golpe continua: troca de golpes).
	if (Rep.Direction == EAttackDirection::Kick)
	{
		if (VictimCombat)
		{
			const EMeleeState VS = VictimCombat->Rep.State;
			VictimCombat->Stamina = FMath::Max(0.f, VictimCombat->Stamina - 10.f);   // chute: -10 de vigor (referencia)
			VictimCombat->LastStaminaSpendTime = Now();
			if (VS != EMeleeState::Incapacitated && VS != EMeleeState::Release)
			{
				VictimCombat->bComboQueued = false;
				VictimCombat->EnterState(EMeleeState::Stunned, VictimCombat->Rep.Direction,
					(VS == EMeleeState::Parry || VS == EMeleeState::Block) ? VictimCombat->GetConfig().StunWhenGuardBroken : 0.6f,
					EMeleeReaction::Kicked, SideOf(Victim, Owner));
			}
		}
		if (ACharacter* VictimChar = Cast<ACharacter>(Victim))
		{
			const FVector Push = (Victim->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
			VictimChar->LaunchCharacter(Push * 520.f + FVector(0.f, 0.f, 120.f), true, false);
		}
		UE_LOG(LogEAWCombat, Log, TEXT("%s chutou %s"), *Owner->GetName(), *Victim->GetName());
		return;
	}

	// Defesa segurada: bloqueia de frente sem contra-ataque; custa mais stamina; sem stamina a guarda quebra.
	if (VictimCombat && VictimCombat->Rep.State == EMeleeState::Block)
	{
		const FMeleeWeaponConfig& VictimConfig = VictimCombat->GetConfig();
		if (IsFacing(Victim, Owner, VictimConfig.ParryHalfAngle))
		{
			if (VictimCombat->SpendStamina(VictimConfig.HeldBlockStaminaCost))
			{
				// Continua defendendo; o estado e reenviado so para mostrar o impacto na guarda.
				VictimCombat->EnterState(EMeleeState::Block, VictimCombat->Rep.Direction, 0.f, EMeleeReaction::BlockImpact, ImpactDirOf(Rep.Direction, bMusketAttacker));
				EnterState(EMeleeState::Recovery, Rep.Direction, Spec ? Spec->Recovery * TimeMultiplier() : 0.5f);
			}
			else
			{
				VictimCombat->Stamina = VictimConfig.GuardBreakStaminaRefund;   // referencia: perde tudo e recupera 30
				VictimCombat->LastStaminaSpendTime = Now();
				VictimCombat->EnterState(EMeleeState::Stunned, VictimCombat->Rep.Direction, VictimConfig.StunWhenGuardBroken, EMeleeReaction::GuardBroken);
				EnterState(EMeleeState::Recovery, Rep.Direction, Spec ? Spec->Recovery * TimeMultiplier() : 0.5f);
			}
			UE_LOG(LogEAWCombat, Log, TEXT("%s bloqueou (defesa segurada) o golpe de %s"), *Victim->GetName(), *Owner->GetName());
			MulticastImpact(Hit.ImpactPoint, EBodyRegion::None, true, Victim);
			return;
		}
	}

	// Parry: defensor na janela de defesa e virado para o atacante.
	if (VictimCombat && VictimCombat->Rep.State == EMeleeState::Parry)
	{
		const FMeleeWeaponConfig& VictimConfig = VictimCombat->GetConfig();
		if (IsFacing(Victim, Owner, VictimConfig.ParryHalfAngle))
		{
			if (VictimCombat->SpendStamina(VictimConfig.ParryBlockStaminaCost))
			{
				VictimCombat->RiposteUntil = Now() + VictimConfig.RiposteWindow;
				// Parry no tempo certo (primeira metade da janela, ~150 ms): desvio; depois disso, impacto na guarda.
				const bool bDeflect = VictimCombat->GetStateAlpha() <= 0.5f;
				VictimCombat->EnterState(EMeleeState::Idle, VictimCombat->Rep.Direction, 0.f,
					bDeflect ? EMeleeReaction::Deflect : EMeleeReaction::BlockImpact, ImpactDirOf(Rep.Direction, bMusketAttacker));
				// O especial defendido deixa o atacante exposto por muito mais tempo.
				EnterState(EMeleeState::Stunned, Rep.Direction, Config.StunWhenParried * (Rep.Direction == EAttackDirection::Special ? 1.8f : 1.f), EMeleeReaction::Parried);
			}
			else
			{
				// Sem stamina: a guarda quebra.
				VictimCombat->Stamina = VictimConfig.GuardBreakStaminaRefund;   // referencia: perde tudo e recupera 30
				VictimCombat->LastStaminaSpendTime = Now();
				VictimCombat->EnterState(EMeleeState::Stunned, VictimCombat->Rep.Direction, VictimConfig.StunWhenGuardBroken, EMeleeReaction::GuardBroken);
				EnterState(EMeleeState::Recovery, Rep.Direction, Spec ? Spec->Recovery * TimeMultiplier() : 0.5f);
			}
			MulticastImpact(Hit.ImpactPoint, EBodyRegion::None, true, Victim);
			return;
		}
	}

	EBodyRegion Region = UBodyRegionLibrary::RegionFromHit(Hit);
	if (Region == EBodyRegion::None)
	{
		Region = EBodyRegion::Torso;
	}
	// O golpe especial atravessa o braco que guarda o peito e entra no tronco.
	if (Rep.Direction == EAttackDirection::Special && Region == EBodyRegion::Arms)
	{
		Region = EBodyRegion::Torso;
	}
	const float* RegionMult = Config.RegionDamageMultiplier.Find(Region);
	float Damage = (Spec ? Spec->BaseDamage : 30.f) * (RegionMult ? *RegionMult : 1.f);
	// Fase 1 (2026-11-30): espadada/machadada na cabeca (corte, nao estocada) mata na hora (e a cabeca esfacela no visual).
	if (Region == EBodyRegion::Head && Rep.Direction != EAttackDirection::Stab && Rep.Direction != EAttackDirection::Kick)
	{
		if (const AEAWCharacter* A = Cast<AEAWCharacter>(Owner))
		{
			if (A->GetWeapon() == EEAWWeapon::Sabre || A->GetWeapon() == EEAWWeapon::Machado) Damage = FMath::Max(Damage, 999.f);
		}
	}
	// (sem golpe final: a sequencia e como a da referencia)

	// Colega de time (mesma nacao): metade do dano (referencia: fServerTeamDamagePercent = 0,5).
	{
		const AEAWCharacter* A = Cast<AEAWCharacter>(Owner); const AEAWCharacter* B = Cast<AEAWCharacter>(Victim);
		if (A && B && A->Nacao == B->Nacao) Damage *= 0.5f;
	}
	// Golpe pelas costas (a vitima nao esta virada para o atacante): mais dano, regra da referencia.
	if (!IsFacing(Victim, Owner, 90.f))
	{
		Damage *= Config.BackstabDamageMult;
	}
	const FVector HitDirection = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal();
	AController* InstigatorController = Owner->GetInstigatorController();
	// Golpe especial: se matar, a vitima toca a animacao de morte propria (marcada antes do dano; desmarcada se sobreviver).
	AEAWCharacter* VictimSoldier = Rep.Direction == EAttackDirection::Special ? Cast<AEAWCharacter>(Victim) : nullptr;
	if (VictimSoldier)
	{
		VictimSoldier->MarkDeathAnim(2);
	}
	// Agonia (2026-11-30): o golpe que mataria arrancando um braco/perna deixa o soldado caido 10 s (pode levar o golpe final).
	bool bAgony = false;
	if (const AEAWCharacter* A = Cast<AEAWCharacter>(Owner))
	{
		AEAWCharacter* VS = Cast<AEAWCharacter>(Victim);
		UWoundComponent* VW = VS ? VS->GetWounds() : nullptr;
		const EEAWWeapon Wp = A->GetWeapon();
		const bool bCutDir = Rep.Direction != EAttackDirection::Stab && Rep.Direction != EAttackDirection::Kick;
		const bool bArmCut = Region == EBodyRegion::Arms && Wp != EEAWWeapon::Mosquete && Wp != EEAWWeapon::Desarmado;
		const bool bLegCut = Region == EBodyRegion::Legs && (Wp == EEAWWeapon::Sabre || Wp == EEAWWeapon::Machado) && bCutDir;
		if (VW && VW->CanFight() && (bArmCut || bLegCut) && Damage >= VW->GetHealth())
		{
			VW->EnterAgony(10.f);
			bAgony = true;
		}
	}
	// Morte rapida pela direcao (2026-11-30, Mixamo): se este golpe matar, cai para o lado para onde o golpe empurra (360 graus).
	// Cabeca/pescoco ficam no ragdoll (degola e cabeca esfacelada precisam da fisica).
	AEAWCharacter* DirVictim = (!VictimSoldier && !bAgony && Region != EBodyRegion::Head && Region != EBodyRegion::Neck) ? Cast<AEAWCharacter>(Victim) : nullptr;
	if (DirVictim)
	{
		DirVictim->MarkDeathAnim(DirVictim->DeathKindForHit((Victim->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D()));
	}
	if (!bAgony)
	{
		UGameplayStatics::ApplyPointDamage(Victim, Damage, HitDirection, Hit, InstigatorController, Owner, UDamageType::StaticClass());
	}
	if (VictimSoldier)
	{
		VictimSoldier->ClearDeathAnimMark();
	}
	if (DirVictim)
	{
		DirVictim->ClearDeathAnimMark();
	}

	// Levar um golpe interrompe quem esta preparando ou se recuperando (troca de golpes no Release continua).
	if (VictimCombat)
	{
		const EMeleeState VictimState = VictimCombat->Rep.State;
		if (VictimState == EMeleeState::Windup || VictimState == EMeleeState::Idle || VictimState == EMeleeState::Recovery
			|| VictimState == EMeleeState::Feint || VictimState == EMeleeState::ParryRecovery || VictimState == EMeleeState::Parry
			|| VictimState == EMeleeState::Block)
		{
			VictimCombat->bComboQueued = false;
			VictimCombat->EnterState(EMeleeState::Stunned, VictimCombat->Rep.Direction, Rep.Direction == EAttackDirection::Special ? 0.9f : 0.35f,
				EMeleeReaction::Hit, SideOf(Victim, Owner));
		}
	}

	MulticastImpact(Hit.ImpactPoint, Region, false, Victim);

	UE_LOG(LogEAWCombat, Log, TEXT("%s acertou %s: regiao=%d dano=%.1f"), *Owner->GetName(), *Victim->GetName(),
		static_cast<int32>(Region), Damage);
}

void UMeleeCombatComponent::MulticastImpact_Implementation(FVector_NetQuantize Location, EBodyRegion Region, bool bParried, AActor* Victim)
{
	if (bDebugDraw && GetWorld())
	{
		DrawDebugSphere(GetWorld(), Location, bParried ? 10.f : 7.f, 10, bParried ? FColor::Yellow : FColor::Red, false, 1.5f);
	}
	OnImpact.Broadcast(Location, Region, bParried, Victim);
}

void UMeleeCombatComponent::OnRep_Rep(const FMeleeStateRep& Old)
{
	TransitionFromPose = LastPose;
	OnStateChanged.Broadcast(Rep.State, Rep.Direction);
}

// ---------------------------------------------------------------------------
// Pose procedural da arma
// ---------------------------------------------------------------------------

FTransform UMeleeCombatComponent::PoseToRelative(const FMeleePose& Pose) const
{
	return FTransform(Pose.Rotation.Quaternion(), PivotBaseLocation + Pose.Offset);
}

FMeleePose UMeleeCombatComponent::ComputePose() const
{
	const FMeleeWeaponConfig& Config = GetConfig();
	const FMeleeAttackSpec* Spec = Config.Attacks.Find(Rep.Direction);
	const float A = GetStateAlpha();

	switch (Rep.State)
	{
	case EMeleeState::Windup:
		return Spec ? LerpPose(TransitionFromPose, Spec->WindupPose, FMath::InterpEaseInOut(0.f, 1.f, A, 2.f)) : Config.GuardPose;

	case EMeleeState::Release:
		// Acelera durante o golpe.
		return Spec ? LerpPose(TransitionFromPose, Spec->EndPose, FMath::InterpEaseIn(0.f, 1.f, A, 1.6f)) : Config.GuardPose;

	case EMeleeState::Recovery:
	case EMeleeState::ParryRecovery:
		return LerpPose(TransitionFromPose, Config.GuardPose, FMath::InterpEaseInOut(0.f, 1.f, A, 2.f));

	case EMeleeState::Block:
		return Config.ParryPose;

	case EMeleeState::Parry:
		// Levanta a guarda rapido, no primeiro quarto da janela.
		return LerpPose(TransitionFromPose, Config.ParryPose, FMath::InterpEaseOut(0.f, 1.f, FMath::Min(1.f, A * 4.f), 2.f));

	case EMeleeState::Feint:
	case EMeleeState::Stunned:
		return LerpPose(TransitionFromPose, Config.GuardPose, FMath::InterpEaseOut(0.f, 1.f, A, 2.f));

	case EMeleeState::Incapacitated:
		return IncapacitatedPose;

	case EMeleeState::Idle:
	default:
		return Config.GuardPose;
	}
}

void UMeleeCombatComponent::UpdateWeaponPose()
{
	if (AnimMesh)
	{
		// A animacao move a arma; aqui so desenhamos a lamina durante o golpe.
		if (bDebugDraw && Rep.State == EMeleeState::Release && GetWorld())
		{
			TArray<FVector> Points;
			GetBladePoints(Points);
			if (Points.Num() >= 2)
			{
				DrawDebugLine(GetWorld(), Points[0], Points.Last(), FColor::Red, false, 0.f, 0, 1.5f);
			}
		}
		return;
	}
	if (!WeaponPivot)
	{
		return;
	}
	const FMeleePose Pose = ComputePose();
	LastPose = Pose;
	WeaponPivot->SetRelativeTransform(PoseToRelative(Pose));

	if (bDebugDraw && Rep.State == EMeleeState::Release && GetWorld())
	{
		TArray<FVector> Points;
		GetBladePoints(Points);
		if (Points.Num() >= 2)
		{
			DrawDebugLine(GetWorld(), Points[0], Points.Last(), FColor::Red, false, 0.f, 0, 1.5f);
		}
	}
}
