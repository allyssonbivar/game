#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MeleeTypes.h"
#include "MeleeCombatComponent.generated.h"

class UMeleeWeaponData;
class UWoundComponent;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMeleeStateChanged, EMeleeState, NewState, EAttackDirection, Direction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnMeleeImpact, FVector, Location, EBodyRegion, Region, bool, bParried, AActor*, Victim);

/**
 * Combate corpo a corpo direcional.
 *
 * Fluxo de um golpe: Idle -> Windup -> Release -> Recovery -> Idle
 *   - Windup: pode fintar (Feint) ou trocar para Parry.
 *   - Release: a lamina e rastreada a cada quadro; acerta quem ela atravessar.
 *   - Release/Recovery: apertar ataque encadeia combo (preparacao mais curta).
 *   - Parry no tempo certo: o atacante fica atordoado e o defensor ganha um contra-ataque rapido (riposte).
 *
 * O servidor e a autoridade. O dono envia pedidos por RPC; o estado volta replicado.
 * A arma e movida de forma procedural (WeaponPivot) ate existirem animacoes proprias.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class EMPIRESATWAR_API UMeleeCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMeleeCombatComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---------- Configuracao ----------

	/** Arma em uso. Se vazio, usa DefaultConfig (sabre). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combate")
	UMeleeWeaponData* WeaponData = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combate")
	FMeleeWeaponConfig DefaultConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina")
	float MaxStamina = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina")
	float StaminaRegenPerSecond = 3.72f;   // referencia (AOCNPC_New): 3 passos/s x 1,24

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stamina")
	float StaminaRegenDelay = 1.5f;   // referencia: 1,5 s depois de gastar

	/** Desenha a lamina e os acertos (para testar). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug")
	bool bDebugDraw = true;

	/** Componente que a arma segue (o personagem define). */
	UFUNCTION(BlueprintCallable, Category = "Combate")
	void SetWeaponPivot(USceneComponent* InPivot);

	/** Usa as animacoes do esqueleto: a lamina e lida dos sockets GripSocket -> TipSocket. */
	UFUNCTION(BlueprintCallable, Category = "Combate")
	void SetAnimatedWeapon(class USkeletalMeshComponent* InMesh);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combate|Animacao")
	FName GripSocket = TEXT("weapon_r");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combate|Animacao")
	FName TipSocket = TEXT("weapon_r_tip");

	/** Distancia do centro do cabo ate o inicio da lamina (cm), no modo animado. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combate|Animacao")
	float AnimBladeStart = 7.5f;

	/** Comprimento da parte que corta (cm). 0 = ate o socket da ponta (sabre/mosquete); faca e machado usam valores curtos. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combate|Animacao")
	float AnimBladeLength = 0.f;

	UFUNCTION(BlueprintPure, Category = "Combate")
	float GetStateDuration() const { return Rep.Duration; }

	const FMeleeWeaponConfig& GetConfig() const;

	// ---------- Comandos (chame no dono; vao ao servidor) ----------

	UFUNCTION(BlueprintCallable, Category = "Combate")
	void RequestAttack(EAttackDirection Direction);

	/** Corte horizontal alternando lado a cada golpe. */
	UFUNCTION(BlueprintCallable, Category = "Combate")
	void RequestSlash();

	UFUNCTION(BlueprintCallable, Category = "Combate")
	void RequestParry();

	UFUNCTION(BlueprintCallable, Category = "Combate")
	void RequestFeint();

	/** Golpe especial: comeca a carregar (braco puxado para tras). */
	void RequestChargeStart();
	/** Solta a carga: bFire = golpe especial (so com a carga completa); senao vira o golpe Fallback. */
	void RequestChargeRelease(bool bFire, EAttackDirection Fallback);
	/** Botao de defesa segurado/solto: depois da janela do parry, segurando, fica em defesa (Block) ate soltar. */
	void RequestBlockHold(bool bHold);
	bool IsBlocking() const { return Rep.State == EMeleeState::Block; }
	/** Combo: 0 = 1o golpe, 1 = 2o, 2 = golpe final (3o clique ou 2 cliques + E). */
	uint8 GetComboStep() const { return Rep.ComboStep; }
	/** Tempo da preparacao no meio do combo vindo da animacao de transicao (a da referencia dura a transicao + 0,1 s).
	 *  O personagem devolve a duracao da ponte "golpe anterior -> este"; 0 = usa o ComboWindup da arma. */
	TFunction<float(EAttackDirection, uint8)> ComboWindupFromAnim;
	EMeleeReaction GetReaction() const { return Rep.Reaction; }
	uint8 GetReactDir() const { return Rep.ReactDir; }
	uint8 GetSerial() const { return Rep.Serial; }
	/** Esquiva: Dir = EAWLado (0 frente, 1 tras, 2 esq, 3 dir). Custa stamina; ha um intervalo entre esquivas. */
	void RequestDodge(uint8 Dir);
	static constexpr float DodgeTime = 0.55f;
	static constexpr float DodgeStaminaCost = 18.f;
	static constexpr float DodgeInvulnerableAlpha = 0.35f;
	/** Pode carregar o golpe especial com esta arma (desarmado nao tem). */
	bool HasSpecial() const { return GetConfig().Attacks.Contains(EAttackDirection::Special); }
	bool IsCharging() const { return Rep.State == EMeleeState::Windup && Rep.Direction == EAttackDirection::Special; }
	/** 0..1 da carga do golpe especial. */
	float GetChargeAlpha() const;
	/** Golpe especial: segundos que faltam para poder usar de novo (0 = pronto). Recarga de SpecialCooldown s depois de cada especial. */
	float GetSpecialCooldownLeft() const;
	static constexpr float SpecialCooldown = 60.f;
	/** Proximo lado do corte (alterna a cada corte). */
	EAttackDirection PeekNextSlash() const { return bNextSlashLeft ? EAttackDirection::SlashLeft : EAttackDirection::SlashRight; }
	void ConsumeNextSlash() { bNextSlashLeft = !bNextSlashLeft; }

	// ---------- Consulta ----------

	UFUNCTION(BlueprintPure, Category = "Combate")
	EMeleeState GetState() const { return Rep.State; }

	UFUNCTION(BlueprintPure, Category = "Combate")
	EAttackDirection GetDirection() const { return Rep.Direction; }

	/** Progresso do estado atual (0..1) - util para AnimBP. */
	UFUNCTION(BlueprintPure, Category = "Combate")
	float GetStateAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Combate")
	float GetStamina() const { return Stamina; }
	/** O dono esta correndo (o personagem avisa a cada quadro): o vigor nao volta correndo (referencia). */
	bool bOwnerSprinting = false;
	/** Gasta vigor fora de golpe/defesa (correr: 2 por segundo na referencia). Pausa a volta como qualquer gasto. */
	void DrainStamina(float Amount);

	UFUNCTION(BlueprintPure, Category = "Combate")
	bool HasRiposte() const;

	/** Usado pela IA para "ler" o adversario. */
	UFUNCTION(BlueprintPure, Category = "Combate")
	float GetTimeToRelease() const;

	UPROPERTY(BlueprintAssignable, Category = "Combate")
	FOnMeleeStateChanged OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combate")
	FOnMeleeImpact OnImpact;

	/** Muda a cada troca de estado (a IA usa para reagir uma vez por golpe). */
	uint8 GetStateSerial() const { return Rep.Serial; }

	/** Chamado pelo servidor quando o dono e incapacitado ou morre. */
	void ForceIncapacitated();

	/** Volta a guarda com stamina cheia (servidor; usado em teste/respawn). */
	void ResetCombat();

protected:
	// RPCs
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerAttack(EAttackDirection Direction);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerParry();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerFeint();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerChargeStart();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerChargeRelease(bool bFire, EAttackDirection Fallback);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerBlockHold(bool bHold);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerDodge(uint8 Dir);
	void HandleDodge(uint8 Dir);
	float DodgeReadyTime = 0.f;
	void HandleBlockHold(bool bHold);

	void HandleChargeStart();
	void HandleChargeRelease(bool bFire, EAttackDirection Fallback);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastImpact(FVector_NetQuantize Location, EBodyRegion Region, bool bParried, AActor* Victim);

	UFUNCTION()
	void OnRep_Rep(const FMeleeStateRep& Old);

	// Logica do servidor
	void HandleAttack(EAttackDirection Direction);
	void HandleParry();
	void HandleFeint();
	void EnterState(EMeleeState NewState, EAttackDirection Direction, float Duration, EMeleeReaction Reaction = EMeleeReaction::None, uint8 ReactDir = 0);
public:
	/** De que lado do defensor esta o atacante (EAWLado: frente, tras, esq, dir). */
	static uint8 SideOf(const AActor* Defender, const AActor* Attacker);
	/** Onde o golpe bate na guarda (EAWLado: alta, esq, dir, estocada). */
	static uint8 ImpactDirOf(EAttackDirection AttackDir, bool bMusketAttacker);
protected:
	void OnStateFinished();
	void StartWindup(EAttackDirection Direction, float WindupTime);
	void TraceBlade();
	void ResolveHit(const FHitResult& Hit);
	bool SpendStamina(float Amount);
	bool IsFacing(const AActor* Defender, const AActor* Attacker, float HalfAngleDeg) const;

	// Visual (todas as maquinas)
	void UpdateWeaponPose();
	FMeleePose ComputePose() const;
	FTransform PoseToRelative(const FMeleePose& Pose) const;
	void GetBladePoints(TArray<FVector>& OutPoints) const;

	float Now() const;
	float TimeMultiplier() const;
	UWoundComponent* GetWounds() const;

	UPROPERTY(ReplicatedUsing = OnRep_Rep)
	FMeleeStateRep Rep;

	UPROPERTY(Replicated)
	float Stamina = 100.f;

	/** Hora do servidor (Now) em que o golpe especial volta a ficar disponivel. */
	UPROPERTY(Replicated)
	float SpecialReadyTime = 0.f;

	UPROPERTY()
	USceneComponent* WeaponPivot = nullptr;

	FVector PivotBaseLocation = FVector::ZeroVector;

	UPROPERTY()
	class USkeletalMeshComponent* AnimMesh = nullptr;

	// So no servidor
	bool bComboQueued = false;
	/** Clique que nao pode encadear (vigor, mesmo golpe 3x, estocada-estocada): fica guardado e sai como golpe novo assim
	 *  que a volta do golpe termina (antes era ignorado e a sequencia parecia travar). */
	bool bFreshQueued = false;
	/** Quantas vezes seguidas o mesmo golpe veio na sequencia (limite MaxIdenticalCombo). */
	uint8 ComboSameCount = 1;
	/** A sequencia pode continuar com este golpe? (regras da referencia: maximo, repeticao, estocada, vigor) */
	bool CanChainCombo(EAttackDirection Direction) const;
	bool bBlockHeld = false;   // jogador segurando o botao de defesa
	bool bChargeFromCombo = false;   // a carga do especial comecou no meio de um combo (soltou cedo = continua o combo)
	uint8 ChargeComboStep = 0;
	/** Proximo golpe encadeado: conta o passo e transforma o 3o em golpe final. */
	void StartComboAttack(EAttackDirection Direction, uint8 PrevStep);
	EAttackDirection QueuedDirection = EAttackDirection::SlashLeft;
	float RiposteUntil = -1.f;
	float LastStaminaSpendTime = -100.f;
	TArray<FVector> PrevBladePoints;
	UPROPERTY()
	TArray<AActor*> HitThisSwing;

	// Dono local: alterna o lado do corte
	bool bNextSlashLeft = true;

	// Pose de onde partem finta/atordoamento (calculada localmente)
	FMeleePose TransitionFromPose;
	FMeleePose LastPose;
};
