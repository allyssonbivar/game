#include "EAWCharacter.h"
#include "Components/DecalComponent.h"
#include "EAWBotController.h"
#include "EAWGameMode.h"
#include "EmpiresAtWar.h"
#include "Combat/MeleeCombatComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/EAWAnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Effects/EAWBloodFX.h"
#include "Effects/EAWSmokeFX.h"
#include "Weapons/EAWFirearmComponent.h"
#include "Weapons/EAWDroppedWeapon.h"
#include "AnimationRuntime.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"

AEAWCharacter::AEAWCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	// A capsula de movimento nao participa do combate; quem recebe golpes sao as hitboxes.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Melee, ECR_Ignore);

	// O corpo NAO gira grudado no mouse: a camera gira na hora e o corpo acompanha com velocidade propria
	// (parado, so vira os pes depois de 70 graus; ate la o tronco torce na cintura). Ver UpdateBodyTurn.
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	// Arranque e freada rapidos (~0,15 s), como no Chivalry; o peso vem da camera, da arma e do giro do corpo.
	GetCharacterMovement()->MaxAcceleration = 1800.f;
	// Freada ~0,15 s (antes 0,07 s: parava "de estalo" e o corpo dava um tranco). Atrito separado so para frear.
	GetCharacterMovement()->BrakingDecelerationWalking = 1150.f;
	GetCharacterMovement()->GroundFriction = 8.f;
	GetCharacterMovement()->bUseSeparateBrakingFriction = true;
	GetCharacterMovement()->BrakingFriction = 2.f;
	GetCharacterMovement()->AirControl = 0.15f;
	GetCharacterMovement()->JumpZVelocity = 380.f;
	// Agachar: a capsula encolhe 30 cm (a camera desce junto) e o quadril da animacao desce os mesmos 30 cm.
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
	GetCharacterMovement()->CrouchedHalfHeight = 58.f;
	GetCharacterMovement()->bCanWalkOffLedgesWhenCrouching = true;
	GetCharacterMovement()->MaxWalkSpeedCrouched = CrouchSpeed;

	// Mira: segue a rotacao de mira no dono, no servidor e nos outros clientes.
	AimRoot = CreateDefaultSubobject<USceneComponent>(TEXT("AimRoot"));
	AimRoot->SetupAttachment(GetCapsuleComponent());
	AimRoot->SetRelativeLocation(FVector(0.f, 0.f, 64.f));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(AimRoot);
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(90.f);

	WeaponPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
	WeaponPivot->SetupAttachment(AimRoot);
	WeaponPivot->SetRelativeLocation(FVector(30.f, 22.f, -24.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// Lamina provisoria: um cubo esticado de 85 cm ao longo do eixo X do pivo.
	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(WeaponPivot);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetRelativeLocation(FVector(12.f + 42.5f, 0.f, 0.f));
	WeaponMesh->SetRelativeScale3D(FVector(0.85f, 0.02f, 0.05f));
	if (CubeMesh.Succeeded())
	{
		WeaponMesh->SetStaticMesh(CubeMesh.Object);
	}

	// Corpo provisorio para os outros jogadores verem o soldado.
	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetRelativeScale3D(FVector(0.55f, 0.55f, 1.7f));
	BodyMesh->SetOwnerNoSee(true);
	if (CylinderMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CylinderMesh.Object);
	}

	// Hitboxes por regiao (tags lidas pelo UBodyRegionLibrary).
	Hitboxes.Add(MakeHitbox(TEXT("HB_Head"), TEXT("Head"), 12.f, 12.f, FVector(0.f, 0.f, 68.f), FRotator::ZeroRotator));
	Hitboxes.Add(MakeHitbox(TEXT("HB_Neck"), TEXT("Neck"), 7.f, 9.f, FVector(0.f, 0.f, 51.f), FRotator::ZeroRotator));
	Hitboxes.Add(MakeHitbox(TEXT("HB_Torso"), TEXT("Torso"), 20.f, 32.f, FVector(0.f, 0.f, 16.f), FRotator::ZeroRotator));
	Hitboxes.Add(MakeHitbox(TEXT("HB_ArmL"), TEXT("Arms"), 7.f, 30.f, FVector(0.f, -28.f, 16.f), FRotator::ZeroRotator));
	Hitboxes.Add(MakeHitbox(TEXT("HB_ArmR"), TEXT("Arms"), 7.f, 30.f, FVector(0.f, 28.f, 16.f), FRotator::ZeroRotator));
	Hitboxes.Add(MakeHitbox(TEXT("HB_Legs"), TEXT("Legs"), 17.f, 44.f, FVector(0.f, 0.f, -44.f), FRotator::ZeroRotator));

	// Esqueleto e animacoes do Blender (Content/Personagem). Sem eles, cai no modo procedural.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SoldierMesh(TEXT("/Game/Personagem/SK_Soldado.SK_Soldado"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_Guarda(TEXT("/Game/Personagem/AS_Sabre_Guarda.AS_Sabre_Guarda"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_CorteEsq(TEXT("/Game/Personagem/AS_Sabre_Corte_Esq.AS_Sabre_Corte_Esq"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_CorteDir(TEXT("/Game/Personagem/AS_Sabre_Corte_Dir.AS_Sabre_Corte_Dir"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_DeCima(TEXT("/Game/Personagem/AS_Sabre_DeCima.AS_Sabre_DeCima"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_Estocada(TEXT("/Game/Personagem/AS_Sabre_Estocada.AS_Sabre_Estocada"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_Parry(TEXT("/Game/Personagem/AS_Sabre_Parry.AS_Sabre_Parry"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_Bloqueado(TEXT("/Game/Personagem/AS_Sabre_Bloqueado.AS_Sabre_Bloqueado"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> A_Finta(TEXT("/Game/Personagem/AS_Sabre_Finta.AS_Sabre_Finta"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F_CorteEsq(TEXT("/Game/Personagem/AS_Sabre_Corte_Esq_FP.AS_Sabre_Corte_Esq_FP"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F_CorteDir(TEXT("/Game/Personagem/AS_Sabre_Corte_Dir_FP.AS_Sabre_Corte_Dir_FP"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F_DeCima(TEXT("/Game/Personagem/AS_Sabre_DeCima_FP.AS_Sabre_DeCima_FP"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F_Parry(TEXT("/Game/Personagem/AS_Sabre_Parry_FP.AS_Sabre_Parry_FP"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F_Bloqueado(TEXT("/Game/Personagem/AS_Sabre_Bloqueado_FP.AS_Sabre_Bloqueado_FP"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F_Finta(TEXT("/Game/Personagem/AS_Sabre_Finta_FP.AS_Sabre_Finta_FP"));
	AnimCorteEsqFP = F_CorteEsq.Get(); AnimCorteDirFP = F_CorteDir.Get(); AnimDeCimaFP = F_DeCima.Get();
	AnimParryFP = F_Parry.Get(); AnimBloqueadoFP = F_Bloqueado.Get(); AnimFintaFP = F_Finta.Get();
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> M_Frente(TEXT("/Game/Personagem/AS_Trote_Frente.AS_Trote_Frente"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> M_Tras(TEXT("/Game/Personagem/AS_Trote_Tras.AS_Trote_Tras"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> M_Esq(TEXT("/Game/Personagem/AS_Trote_Esq.AS_Trote_Esq"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> M_Dir(TEXT("/Game/Personagem/AS_Trote_Dir.AS_Trote_Dir"));
	static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> M_Correr(TEXT("/Game/Personagem/AS_Sabre_Correr.AS_Sabre_Correr"));
	AnimAndarFrente = M_Frente.Get(); AnimAndarTras = M_Tras.Get(); AnimAndarEsq = M_Esq.Get(); AnimAndarDir = M_Dir.Get(); AnimCorrer = M_Correr.Get();
	{
		static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> D0(TEXT("/Game/Personagem/AS_Trote_FrenteDir.AS_Trote_FrenteDir"));
		static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> D1(TEXT("/Game/Personagem/AS_Trote_FrenteEsq.AS_Trote_FrenteEsq"));
		static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> D2(TEXT("/Game/Personagem/AS_Trote_TrasDir.AS_Trote_TrasDir"));
		static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> D3(TEXT("/Game/Personagem/AS_Trote_TrasEsq.AS_Trote_TrasEsq"));
		AnimTroteDiag[0] = D0.Get(); AnimTroteDiag[1] = D1.Get(); AnimTroteDiag[2] = D2.Get(); AnimTroteDiag[3] = D3.Get();
	}
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> P_Cabeca(TEXT("/Game/Personagem/Pecas/SK_Peca_Cabeca.SK_Peca_Cabeca"));
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> P_BracoE(TEXT("/Game/Personagem/Pecas/SK_Peca_BracoE.SK_Peca_BracoE"));
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> P_BracoD(TEXT("/Game/Personagem/Pecas/SK_Peca_BracoD.SK_Peca_BracoD"));
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> P_PernaE(TEXT("/Game/Personagem/Pecas/SK_Peca_PernaE.SK_Peca_PernaE"));
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> P_PernaD(TEXT("/Game/Personagem/Pecas/SK_Peca_PernaD.SK_Peca_PernaD"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> P_Cap(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> P_CapMat(TEXT("/Game/Efeitos/M_Sangue.M_Sangue"));
	PecaCabeca = P_Cabeca.Get(); PecaBracoE = P_BracoE.Get(); PecaBracoD = P_BracoD.Get();
	PecaPernaE = P_PernaE.Get(); PecaPernaD = P_PernaD.Get(); CapMesh = P_Cap.Get(); CapMaterial = P_CapMat.Get();
	{
		// Fardas (Modelos/fardas -> Scripts/import_fardas.py). Sem elas, fica o manequim SK_Soldado.
		static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> NFR(TEXT("/Game/Personagem/Fardas/SK_Soldado_FR.SK_Soldado_FR"));
		static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> NGB(TEXT("/Game/Personagem/Fardas/SK_Soldado_GB.SK_Soldado_GB"));
		MeshNacao[0] = NFR.Get(); MeshNacao[1] = NGB.Get();
#define EAW_PECA(I, Path) { static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> F(TEXT(Path)); PecasNacao[I] = F.Get(); }
		EAW_PECA(0, "/Game/Personagem/Fardas/Pecas/SK_Peca_FR_Cabeca.SK_Peca_FR_Cabeca");
		EAW_PECA(1, "/Game/Personagem/Fardas/Pecas/SK_Peca_FR_BracoE.SK_Peca_FR_BracoE");
		EAW_PECA(2, "/Game/Personagem/Fardas/Pecas/SK_Peca_FR_BracoD.SK_Peca_FR_BracoD");
		EAW_PECA(3, "/Game/Personagem/Fardas/Pecas/SK_Peca_FR_PernaE.SK_Peca_FR_PernaE");
		EAW_PECA(4, "/Game/Personagem/Fardas/Pecas/SK_Peca_FR_PernaD.SK_Peca_FR_PernaD");
		EAW_PECA(5, "/Game/Personagem/Fardas/Pecas/SK_Peca_FR_CoxaE.SK_Peca_FR_CoxaE");
		EAW_PECA(6, "/Game/Personagem/Fardas/Pecas/SK_Peca_FR_CoxaD.SK_Peca_FR_CoxaD");
		EAW_PECA(7, "/Game/Personagem/Fardas/Pecas/SK_Peca_GB_Cabeca.SK_Peca_GB_Cabeca");
		EAW_PECA(8, "/Game/Personagem/Fardas/Pecas/SK_Peca_GB_BracoE.SK_Peca_GB_BracoE");
		EAW_PECA(9, "/Game/Personagem/Fardas/Pecas/SK_Peca_GB_BracoD.SK_Peca_GB_BracoD");
		EAW_PECA(10, "/Game/Personagem/Fardas/Pecas/SK_Peca_GB_PernaE.SK_Peca_GB_PernaE");
		EAW_PECA(11, "/Game/Personagem/Fardas/Pecas/SK_Peca_GB_PernaD.SK_Peca_GB_PernaD");
		EAW_PECA(12, "/Game/Personagem/Fardas/Pecas/SK_Peca_GB_CoxaE.SK_Peca_GB_CoxaE");
		EAW_PECA(13, "/Game/Personagem/Fardas/Pecas/SK_Peca_GB_CoxaD.SK_Peca_GB_CoxaD");
#undef EAW_PECA
	}
	AnimGuarda = A_Guarda.Object; AnimCorteEsq = A_CorteEsq.Object; AnimCorteDir = A_CorteDir.Object; AnimDeCima = A_DeCima.Object;
	AnimEstocada = A_Estocada.Object; AnimParry = A_Parry.Object; AnimBloqueado = A_Bloqueado.Object; AnimFinta = A_Finta.Object;
	if (SoldierMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(MeshNacao[0] ? MeshNacao[0] : SoldierMesh.Object);
		// O FBX chega olhando para +Y e com os pes na origem.
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -88.f), FRotator(0.f, -90.f, 0.f));
		GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		GetMesh()->SetCollisionResponseToChannel(ECC_Melee, ECR_Ignore);
		// Animador em camadas (pernas = movimento, tronco = combate).
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetMesh()->SetAnimInstanceClass(UEAWAnimInstance::StaticClass());
	}

	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->SetupAttachment(AimRoot);
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->SetCastShadow(false);
	FirstPersonMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonMesh->SetVisibility(false);
	FirstPersonMesh->SetComponentTickEnabled(false);
	if (SoldierMesh.Succeeded())
	{
		FirstPersonMesh->SetSkeletalMesh(MeshNacao[0] ? MeshNacao[0] : SoldierMesh.Object);
	}

	Combat = CreateDefaultSubobject<UMeleeCombatComponent>(TEXT("Combat"));
	Wounds = CreateDefaultSubobject<UWoundComponent>(TEXT("Wounds"));
	Firearm = CreateDefaultSubobject<UEAWFirearmComponent>(TEXT("Firearm"));

	// Armas: malhas no mesmo esqueleto do soldado, seguindo a pose do corpo (3a pessoa) ou dos bracos (1a pessoa).
	WeaponTP = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponTP"));
	WeaponTP->SetupAttachment(GetMesh());
	WeaponTP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponTP->SetOwnerNoSee(true);
	WeaponTP->bCastHiddenShadow = true;
	WeaponFP = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponFP"));
	WeaponFP->SetupAttachment(FirstPersonMesh);
	WeaponFP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponFP->SetOnlyOwnerSee(true);
	WeaponFP->SetCastShadow(false);
	WeaponFP->SetVisibility(false);
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> W_Mosq(TEXT("/Game/Armas/SK_Arma_Mosquete.SK_Arma_Mosquete"));
	static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> W_Sabre(TEXT("/Game/Armas/SK_Arma_Sabre.SK_Arma_Sabre"));
	MeshMosquete = W_Mosq.Get(); MeshSabre = W_Sabre.Get();
#define EAW_ANIM(Var, Name) { static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F(TEXT("/Game/Personagem/" Name "." Name)); Var = F.Get(); }
	EAW_ANIM(AnimMGuarda, "AS_Mosquete_Guarda"); EAW_ANIM(AnimMErguer, "AS_Mosquete_Erguer"); EAW_ANIM(AnimMMira, "AS_Mosquete_Mira");
	EAW_ANIM(AnimMTiro, "AS_Mosquete_Tiro"); EAW_ANIM(AnimMBaixar, "AS_Mosquete_Baixar"); EAW_ANIM(AnimMRecarga, "AS_Mosquete_Recarga");
	EAW_ANIM(AnimMGuardaFP, "AS_Mosquete_Guarda_FP"); EAW_ANIM(AnimMErguerFP, "AS_Mosquete_Erguer_FP"); EAW_ANIM(AnimMMiraFP, "AS_Mosquete_Mira_FP");
	EAW_ANIM(AnimMTiroFP, "AS_Mosquete_Tiro_FP"); EAW_ANIM(AnimMBaixarFP, "AS_Mosquete_Baixar_FP"); EAW_ANIM(AnimMRecargaFP, "AS_Mosquete_Recarga_FP");
	EAW_ANIM(AnimMCoronhada, "AS_Mosquete_Coronhada"); EAW_ANIM(AnimMCoronhadaFP, "AS_Mosquete_Coronhada_FP");
	EAW_ANIM(AnimMEstocada, "AS_Mosquete_Estocada"); EAW_ANIM(AnimMEstocadaFP, "AS_Mosquete_Estocada_FP");
	EAW_ANIM(AnimMEstocadaLonga, "AS_Mosquete_EstocadaLonga"); EAW_ANIM(AnimMEstocadaLongaFP, "AS_Mosquete_EstocadaLonga_FP");
	EAW_ANIM(AnimMAparoDir, "AS_Mosquete_AparoDir"); EAW_ANIM(AnimMAparoDirFP, "AS_Mosquete_AparoDir_FP");
	EAW_ANIM(AnimMAparoEsq, "AS_Mosquete_AparoEsq"); EAW_ANIM(AnimMAparoEsqFP, "AS_Mosquete_AparoEsq_FP");
	EAW_ANIM(AnimMortePescoco, "AS_Morte_Pescoco");
	EAW_ANIM(AnimMorteEspecial, "AS_Morte_Especial");
#define EAW_MORTE(Var, Name) { static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F(TEXT("/Game/Personagem/Mortes/" Name "." Name)); Var = F.Get(); }
	EAW_MORTE(AnimMorteFrente, "AS_Morte_Frente"); EAW_MORTE(AnimMorteCostas, "AS_Morte_Costas");
	EAW_MORTE(AnimMorteEsq, "AS_Morte_Esq"); EAW_MORTE(AnimMorteDireita, "AS_Morte_Dir");
	EAW_MORTE(AnimMorteAgachado, "AS_Morte_Agachado"); EAW_MORTE(AnimMorteAgachadoFrente, "AS_Morte_AgachadoCabeca");
	EAW_MORTE(AnimAgoniaQueda, "AS_Agonia_QuedaOmbro"); EAW_MORTE(AnimAgoniaLaco, "AS_Agonia_Contorcendo");
#undef EAW_MORTE
	EAW_ANIM(AnimSabreEspecial, "AS_Sabre_Especial"); EAW_ANIM(AnimSabreEspecialFP, "AS_Sabre_Especial_FP");
	EAW_ANIM(AnimMEspecial, "AS_Mosquete_Especial"); EAW_ANIM(AnimMEspecialFP, "AS_Mosquete_Especial_FP");
	EAW_ANIM(AnimMBloqueado, "AS_Mosquete_Bloqueado"); EAW_ANIM(AnimMBloqueadoFP, "AS_Mosquete_Bloqueado_FP");
	EAW_ANIM(AnimMFinta, "AS_Mosquete_Finta"); EAW_ANIM(AnimMFintaFP, "AS_Mosquete_Finta_FP");
	EAW_ANIM(AnimMGuardaBaioneta, "AS_Mosquete_GuardaBaioneta"); EAW_ANIM(AnimMGuardaBaionetaFP, "AS_Mosquete_GuardaBaioneta_FP");
	EAW_ANIM(AnimMAparoAlto, "AS_Mosquete_AparoAlto"); EAW_ANIM(AnimMAparoAltoFP, "AS_Mosquete_AparoAlto_FP");
	EAW_ANIM(AnimAgachadoParado, "AS_Agachado_Parado");
	EAW_ANIM(AnimSabreCorrendo, "AS_Sabre_Correndo"); EAW_ANIM(AnimSabreSalto, "AS_Sabre_Salto");
	EAW_ANIM(AnimSabreCorrendoFP, "AS_Sabre_Correndo_FP"); EAW_ANIM(AnimSabreSaltoFP, "AS_Sabre_Salto_FP"); EAW_ANIM(AnimChute, "AS_Chute");
	EAW_ANIM(AnimMChute, "AS_Mosquete_Chute"); EAW_ANIM(AnimMChuteFP, "AS_Mosquete_Chute_FP");
	EAW_ANIM(AnimAgachadoFrente, "AS_Agachado_Frente"); EAW_ANIM(AnimAgachadoTras, "AS_Agachado_Tras");
	EAW_ANIM(AnimAgachadoEsq, "AS_Agachado_Esq"); EAW_ANIM(AnimAgachadoDir, "AS_Agachado_Dir");
#undef EAW_ANIM
	{
		static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> W_Faca(TEXT("/Game/Armas/SK_Arma_Faca.SK_Arma_Faca"));
		static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> W_Machado(TEXT("/Game/Armas/SK_Arma_Machado.SK_Arma_Machado"));
		MeshFaca = W_Faca.Get(); MeshMachado = W_Machado.Get();
		static ConstructorHelpers::FObjectFinderOptional<USkeletalMesh> W_Pistola(TEXT("/Game/Armas/SK_Arma_Pistola.SK_Arma_Pistola"));
		MeshPistola = W_Pistola.Get();
#define EAW_ANIM2(Var, Name) { static ConstructorHelpers::FObjectFinderOptional<UAnimSequence> F(TEXT("/Game/Personagem/" Name "." Name)); Var = F.Get(); }
		EAW_ANIM2(AnimPGuarda, "AS_Pistola_Guarda"); EAW_ANIM2(AnimPGuardaFP, "AS_Pistola_Guarda_FP");
		EAW_ANIM2(AnimPErguer, "AS_Pistola_Erguer"); EAW_ANIM2(AnimPErguerFP, "AS_Pistola_Erguer_FP");
		EAW_ANIM2(AnimPMira, "AS_Pistola_Mira"); EAW_ANIM2(AnimPMiraFP, "AS_Pistola_Mira_FP");
		EAW_ANIM2(AnimPTiro, "AS_Pistola_Tiro"); EAW_ANIM2(AnimPTiroFP, "AS_Pistola_Tiro_FP");
		EAW_ANIM2(AnimPBaixar, "AS_Pistola_Baixar"); EAW_ANIM2(AnimPBaixarFP, "AS_Pistola_Baixar_FP");
		EAW_ANIM2(AnimPRecarga, "AS_Pistola_Recarga"); EAW_ANIM2(AnimPRecargaFP, "AS_Pistola_Recarga_FP");
#undef EAW_ANIM2
	}

	// O GameMode cria o controlador do bot explicitamente; os jogadores usam PlayerController.
	AIControllerClass = AEAWBotController::StaticClass();
	AutoPossessAI = EAutoPossessAI::Disabled;
}

UCapsuleComponent* AEAWCharacter::MakeHitbox(FName Name, FName RegionTag, float Radius, float HalfHeight, const FVector& Location, const FRotator& Rotation)
{
	UCapsuleComponent* Hitbox = CreateDefaultSubobject<UCapsuleComponent>(Name);
	Hitbox->SetupAttachment(GetCapsuleComponent());
	Hitbox->InitCapsuleSize(Radius, FMath::Max(Radius, HalfHeight));
	Hitbox->SetRelativeLocationAndRotation(Location, Rotation);
	Hitbox->ComponentTags.Add(RegionTag);
	Hitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Hitbox->SetCollisionObjectType(ECC_WorldDynamic);
	Hitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	Hitbox->SetCollisionResponseToChannel(ECC_Melee, ECR_Block);
	Hitbox->SetGenerateOverlapEvents(false);
	Hitbox->SetCanEverAffectNavigation(false);
	Hitbox->SetOwnerNoSee(true);
	Hitbox->SetHiddenInGame(false);
	Hitbox->ShapeColor = RegionTag == TEXT("Head") || RegionTag == TEXT("Neck") ? FColor::Red
		: RegionTag == TEXT("Torso") ? FColor::Orange
		: RegionTag == TEXT("Arms") ? FColor::Blue
		: FColor::Green;
	return Hitbox;
}

void AEAWCharacter::BeginPlay()
{
	Super::BeginPlay();

	BodyMeshBaseLocation = BodyMesh->GetRelativeLocation();
	if (!HasAuthority() && FParse::Param(FCommandLine::Get(), TEXT("EAWCampo")))
	{
		AEAWGameMode::SpawnTestField(GetWorld());   // o cliente nao tem GameMode: cria o chao de teste localmente
	}
	AplicarNacao();   // o GameMode ja definiu a nacao (spawn adiado); nos clientes chegou junto com o ator
	Combat->SetWeaponPivot(WeaponPivot);
	// Sequencia de golpes (faca, sabre, machado): a preparacao do golpe encadeado dura a ponte feita da transicao da referencia.
	Combat->ComboWindupFromAnim = [this](EAttackDirection Dir, uint8 Step) -> float
	{
		if (CurrentWeapon != EEAWWeapon::Faca && CurrentWeapon != EEAWWeapon::Sabre && CurrentWeapon != EEAWWeapon::Machado)
		{
			return 0.f;
		}
		UAnimSequence* A = nullptr; UAnimSequence* AFP = nullptr; FString Id; int32 W = 0, R = 0, L = 0;
		ChooseAttackAnim(Dir, Step, A, AFP, Id, W, R, L);
		if (LastAttackId.IsEmpty() || Id.IsEmpty() || Id == LastAttackId)
		{
			return 0.f;
		}
		UAnimSequence* B = CombatAnim(FamilyPrefix() + FString::Printf(TEXT("Combo_%s_%s"), *LastAttackId, *Id), false);
		if (!B) return 0.f;
		// Regra da referencia: transicao = animacao XparaY + 0,1 s, na MESMA proporcao do 1o golpe. O 1o golpe do jogo prepara em
		// Spec->Windup (0,45 s) contra 0,67 s da referencia; as transicoes vinham no tempo cheio dela (ate 0,80 s): o 2o golpe
		// saia quase 2x mais lento que o 1o e a sequencia parecia travar (2026-11-30).
		const FMeleeAttackSpec* S = Combat->GetConfig().Attacks.Find(Dir);
		const float Escala = S ? S->Windup / 0.67f : 0.67f;
		return (B->SequenceLength + 0.1f) * Escala;
	};
	Wounds->OnWounded.AddDynamic(this, &AEAWCharacter::HandleWounded);
	Combat->OnImpact.AddDynamic(this, &AEAWCharacter::HandleImpact);
	Firearm->OnStateChanged.AddDynamic(this, &AEAWCharacter::HandleFirearmState);
if (FParse::Param(FCommandLine::Get(), TEXT("EAWDiagBala")))	{		for (USkeletalMesh* M : { GetMesh()->SkeletalMesh, MeshSabre, MeshFaca, MeshPistola, MeshMosquete })		{			if (!M) continue;			const int32 I = M->GetRefSkeleton().FindBoneIndex(TEXT("weapon_r"));			const FTransform T = I != INDEX_NONE ? FAnimationRuntime::GetComponentSpaceTransformRefPose(M->GetRefSkeleton(), I) : FTransform::Identity;			UE_LOG(LogEAWCombat, Log, TEXT("diag ref %s weapon_r: rot=%s pos=%s escala=%s ossos=%d"), *M->GetName(), *T.Rotator().ToString(), *T.GetLocation().ToString(), *T.GetScale3D().ToString(), M->GetRefSkeleton().GetNum());		}	}
	if (FParse::Param(FCommandLine::Get(), TEXT("EAWRecargaRapida")))
	{
		Firearm->Config.ReloadTime = 3.f;   // teste: varios tiros em pouco tempo
	}
	WeaponTP->SetMasterPoseComponent(GetMesh(), true);   // forca: trocar a malha exige refazer o mapa de ossos
	WeaponFP->SetMasterPoseComponent(FirstPersonMesh, true);

	bAnimated = GetMesh()->SkeletalMesh && AnimGuarda && AnimCorteEsq && AnimCorteDir && AnimDeCima && AnimEstocada
		&& AnimParry && AnimBloqueado && AnimFinta;
	if (UEAWAnimInstance* AnimLayers = Cast<UEAWAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		AnimLayers->WalkForward = AnimAndarFrente; AnimLayers->WalkBack = AnimAndarTras;
		AnimLayers->WalkLeft = AnimAndarEsq; AnimLayers->WalkRight = AnimAndarDir; AnimLayers->Run = AnimCorrer;
		AnimLayers->SpeedForward = WalkSpeed; AnimLayers->SpeedBack = WalkSpeed * BackSpeedScale;
		AnimLayers->SpeedSide = WalkSpeed * SideSpeedScale; AnimLayers->SpeedRun = SprintSpeed;
		AnimLayers->WalkCycle = 19.f / 30.f;   // trote: ciclo de 19 quadros nas 4 direcoes
		AnimLayers->CrouchIdle = AnimAgachadoParado;
		for (int32 k = 0; k < 4; ++k) { AnimLayers->WalkDiag[k] = AnimTroteDiag[k]; }
		// Velocidade das diagonais com a elipse de velocidades (frente 1, lado SideSpeedScale, tras BackSpeedScale) a 45 graus.
		AnimLayers->SpeedDiagFwd = WalkSpeed / FMath::Sqrt(0.5f + 0.5f / FMath::Square(SideSpeedScale));
		AnimLayers->SpeedDiagBack = WalkSpeed / FMath::Sqrt(0.5f / FMath::Square(BackSpeedScale) + 0.5f / FMath::Square(SideSpeedScale));
		AnimLayers->CrouchWalk[0] = AnimAgachadoFrente; AnimLayers->CrouchWalk[1] = AnimAgachadoTras;
		AnimLayers->CrouchWalk[2] = AnimAgachadoEsq; AnimLayers->CrouchWalk[3] = AnimAgachadoDir;
		// Item 5 (2026-11-30): pernas pela referencia (andar 8 direcoes, correr com diagonais, agachado, pulo) quando importadas.
		// Velocidades medidas no pe apoiado de cada animacao (Modelos/animacoes/dados/locomocao.json); o lado usa o valor da
		// direita nos dois (na esquerda o pe cruza e a medida sai baixa).
		auto L = [this](const TCHAR* N) { return CombatAnim(FString(TEXT("AS_Loco_")) + N, false); };
		if (UAnimSequence* LF = L(TEXT("Frente")))
		{
			AnimLayers->WalkForward = LF; AnimLayers->WalkBack = L(TEXT("Tras"));
			AnimLayers->WalkLeft = L(TEXT("Esq")); AnimLayers->WalkRight = L(TEXT("Dir"));
			AnimLayers->WalkDiag[0] = L(TEXT("FrenteDir")); AnimLayers->WalkDiag[1] = L(TEXT("FrenteEsq"));
			AnimLayers->WalkDiag[2] = L(TEXT("TrasDir")); AnimLayers->WalkDiag[3] = L(TEXT("TrasEsq"));
			AnimLayers->SpeedForward = 319.f; AnimLayers->SpeedDiagFwd = 312.f; AnimLayers->SpeedSide = 243.f;
			AnimLayers->SpeedBack = 216.f; AnimLayers->SpeedDiagBack = 216.f;
			AnimLayers->bUseClipCycles = true;
		}
		if (UAnimSequence* LR = L(TEXT("Correr")))
		{
			AnimLayers->Run = LR; AnimLayers->SpeedRun = 393.f; AnimLayers->RunCycle = LR->SequenceLength;
			AnimLayers->RunDiag[0] = L(TEXT("CorrerFrenteDir")); AnimLayers->RunDiag[1] = L(TEXT("CorrerFrenteEsq"));
		}
		if (UAnimSequence* LC = L(TEXT("AgachadoParado")))
		{
			AnimLayers->CrouchIdle = LC;
			AnimLayers->CrouchWalk[0] = L(TEXT("AgachadoFrente")); AnimLayers->CrouchWalk[1] = L(TEXT("AgachadoTras"));
			AnimLayers->CrouchWalk[2] = L(TEXT("AgachadoEsq")); AnimLayers->CrouchWalk[3] = L(TEXT("AgachadoDir"));
			AnimLayers->CrouchSpeedForward = 244.f; AnimLayers->CrouchSpeedBack = 193.f; AnimLayers->CrouchSpeedSide = 187.f;
			AnimLayers->CrouchCycle = AnimLayers->CrouchWalk[0] ? AnimLayers->CrouchWalk[0]->SequenceLength : 1.7f;
		}
		AnimLayers->JumpUp = L(TEXT("PuloSubir")); AnimLayers->JumpAir = L(TEXT("PuloAr"));
		AnimLayers->JumpPre = L(TEXT("PuloPrepara")); AnimLayers->JumpLand = L(TEXT("PuloPouso"));
	}
	if (bAnimated)
	{
		Combat->SetAnimatedWeapon(GetMesh());
		Combat->OnStateChanged.AddDynamic(this, &AEAWCharacter::HandleCombatState);
		BodyMesh->SetVisibility(false);
		WeaponMesh->SetVisibility(false);
		// Camera na altura dos olhos do modelo (158 cm do chao).
		AimRoot->SetRelativeLocation(FVector(6.f, 0.f, 70.f));
		if (IsLocallyControlled() && IsPlayerControlled())
		{
			SetupFirstPerson();
		}
		ApplyWeaponVisuals();

		// Conferencia de orientacao: o pe aponta para a frente do personagem?
		const FVector Foot = GetMesh()->GetSocketLocation(TEXT("foot_r"));
		const FVector Ball = GetMesh()->GetSocketLocation(TEXT("ball_r"));
		UE_LOG(LogEAWCombat, Log, TEXT("%s esqueleto ok; pe x frente = %.2f; altura cabeca = %.1f cm"), *GetName(),
			FVector::DotProduct((Ball - Foot).GetSafeNormal2D(), GetActorForwardVector()),
			GetMesh()->GetSocketLocation(TEXT("head")).Z - (GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	}
	else
	{
		UE_LOG(LogEAWCombat, Warning, TEXT("%s sem esqueleto/animacoes: usando arma procedural"), *GetName());
	}

	for (UCapsuleComponent* Hitbox : Hitboxes)
	{
		Hitbox->SetHiddenInGame(!bShowHitboxes);
	}
	ApplyMovementSpeed();
}

void AEAWCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEAWCharacter, bSprinting);
	DOREPLIFETIME(AEAWCharacter, bSwitchPending);
	DOREPLIFETIME(AEAWCharacter, PendingWeapon);
	DOREPLIFETIME(AEAWCharacter, CurrentWeapon);
	DOREPLIFETIME(AEAWCharacter, bBayonet);
	DOREPLIFETIME(AEAWCharacter, DeathAnimKind);
	DOREPLIFETIME(AEAWCharacter, Nacao);
	DOREPLIFETIME(AEAWCharacter, PrimaryWeapon);
	DOREPLIFETIME(AEAWCharacter, SecondaryWeapon);
}

void AEAWCharacter::UpdateSpecialGuide(float Dt)
{
	if (SpecialGuideTime <= 0.f)
	{
		return;
	}
	SpecialGuideTime -= Dt;
	AEAWCharacter* T = SpecialGuideTarget.Get();
	if (!T || !T->Wounds->CanFight() || SpecialGuideTime <= 0.f)
	{
		SpecialGuideTime = 0.f;
		return;
	}
	// Onde a ponta da faca termina no especial (medido no jogo, espaco do soldado): 81 cm a frente, 40 a direita, 50 acima
	// do centro. O alvo deve ficar 72 a frente e 34 a direita, para a ponta entrar ~10 cm no peito/ombro.
	const FVector Fwd = GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	FVector Want = T->GetActorLocation() - Fwd * 72.f - Right * 34.f - GetActorLocation();
	Want.Z = 0.f;
	FVector V = Want * 30.f;   // ~33 ms para fechar a diferenca
	V = V.GetClampedToMaxSize(1400.f);   // 14 m/s: o maximo de um bote humano
	GetCharacterMovement()->Velocity.X = V.X;
	GetCharacterMovement()->Velocity.Y = V.Y;
}

void AEAWCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Mesma rotacao de mira em todas as maquinas: o servidor rastreia a lamina com ela.
	// Dono: rotacao do controle (a "base aim" do jogador inclui a camera - com o balanco, acumulava e a imagem tombava).
	AimRoot->SetWorldRotation((IsLocallyControlled() && Controller) ? GetControlRotation() : GetBaseAimRotation());
	UpdateSpecialGuide(DeltaSeconds);
	// Correr gasta vigor (referencia: 2 por segundo) e o vigor nao volta correndo; sem vigor, para de correr.
	if (HasAuthority())
	{
		const bool bRunning = bSprinting && GetVelocity().Size2D() > 250.f;
		Combat->bOwnerSprinting = bRunning;
		if (bRunning)
		{
			Combat->DrainStamina(2.f * DeltaSeconds);
			if (Combat->GetStamina() <= 0.f) { StopSprint(); }
		}
	}
	// Correndo em guarda com arma branca: troca a guarda pela pose de corrida (e volta quando para).
	{
		const bool bFire = IsFirearmWeapon(CurrentWeapon) && !bBayonet;
		const bool bRun = bSprinting && GetVelocity().Size2D() > 250.f && !IsSwitching() && Wounds->CanFight()
			&& (bFire ? Firearm->GetState() == EFirearmState::Lowered : Combat->GetState() == EMeleeState::Idle);
		if (bRun != bRunPose && bAnimated)
		{
			bRunPose = bRun;
			if (bFire) HandleFirearmState(Firearm->GetState(), Firearm->GetStage());
			else HandleCombatState(EMeleeState::Idle, Combat->GetDirection());
		}
	}
	if (bIsCrouched && IsLocallyControlled() && !CanCrouchWithWeapon() && !IsSwitching())
	{
		UnCrouch();   // trocou para arma branca ou baioneta (X): levanta
	}
	// Teste -EAWAgachado: o soldado do jogador fica agachado (com -EAWAutoAndar anda agachado; com -EAWAutoTiro atira agachado).
	static const bool bTestCrouch = FParse::Param(FCommandLine::Get(), TEXT("EAWAgachado"));
	if (bTestCrouch && !bIsCrouched && IsLocallyControlled() && IsPlayerControlled() && CanCrouchWithWeapon() && GetWorld()->GetTimeSeconds() > 0.5f)
	{
		Crouch();
	}

	// Teste -EAWAutoAndar: frente 1,5 s, direita 1 s, tras 1 s, gira 120 graus em 0,8 s, parado 1 s (em ciclo).
	static const bool bAutoWalk = FParse::Param(FCommandLine::Get(), TEXT("EAWAutoAndar"));
	if (bAutoWalk && IsLocallyControlled() && IsPlayerControlled() && Controller)
	{
		AutoWalkTime += DeltaSeconds;
		const float T = FMath::Fmod(AutoWalkTime, 5.3f);
		if (T < 1.5f) MoveForward(1.f);
		else if (T < 2.5f) MoveRight(1.f);
		else if (T < 3.5f) MoveForward(-1.f);
		else if (T < 4.3f) Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(0.f, 150.f * DeltaSeconds, 0.f));
	}
	// Teste -EAWRoteiroMov: roteiro fixo de 14 s para medir a suavidade (partir, parar, diagonais, inverter, virar no lugar,
	// andar virando). Com -EAWDiagMov grava por quadro pes/maos/arma em Saved/Logs/diagmov.csv.
	static const bool bRoute = FParse::Param(FCommandLine::Get(), TEXT("EAWRoteiroMov"));
	if (bRoute && IsLocallyControlled() && IsPlayerControlled() && Controller)
	{
		AutoWalkTime += DeltaSeconds;
		const float T = FMath::Fmod(AutoWalkTime, 14.f);
		auto Turn = [&](float DegPerSec) { Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(0.f, DegPerSec * DeltaSeconds, 0.f)); };
		if (T < 1.5f) { MoveForward(1.f); }
		else if (T < 2.3f) {}
		else if (T < 3.8f) { MoveForward(1.f); MoveRight(1.f); }
		else if (T < 4.6f) {}
		else if (T < 6.1f) { MoveForward(-1.f); MoveRight(-1.f); }
		else if (T < 7.1f) { MoveRight(-1.f); }
		else if (T < 8.4f) { MoveRight(1.f); }
		else if (T < 9.2f) {}
		else if (T < 10.0f) { Turn(112.f); }
		else if (T < 11.0f) {}
		else if (T < 12.5f) { MoveForward(1.f); Turn(60.f); }
		else if (T < 13.3f) { MoveForward(-1.f); }
	}
	// Teste -EAWOlharP=P -EAWOlharG=G: camera inclinada P graus (negativo = para baixo), girando G graus/s (item 7: ver a sombra).
	static float OlharP = 0.f, OlharG = 0.f;
	static const bool bOlhar = FParse::Value(FCommandLine::Get(), TEXT("EAWOlharP="), OlharP);
	static const bool bOlharG = FParse::Value(FCommandLine::Get(), TEXT("EAWOlharG="), OlharG);
	if (bOlhar && IsLocallyControlled() && IsPlayerControlled() && Controller)
	{
		FRotator R = Controller->GetControlRotation();
		R.Pitch = OlharP; R.Yaw += (bOlharG ? OlharG : 0.f) * DeltaSeconds;
		Controller->SetControlRotation(R);
	}
	// Teste -EAWAutoGolpe=Chute|Salto|Correndo: o soldado do jogador repete o golpe novo (fase 2) contra o bot.
	static FString AutoGolpe;
	static const bool bAutoGolpe = FParse::Value(FCommandLine::Get(), TEXT("EAWAutoGolpe="), AutoGolpe);
	if (bAutoGolpe && IsLocallyControlled() && IsPlayerControlled() && Controller && GetWorld()->GetTimeSeconds() > 1.5f)
	{
		const float Prev = AutoWalkTime;
		AutoWalkTime += DeltaSeconds;
		auto Crossed = [&](float Cycle, float At) { return FMath::Fmod(Prev, Cycle) < At && FMath::Fmod(AutoWalkTime, Cycle) >= At; };
		if (AutoGolpe == TEXT("Chute") && Crossed(2.2f, 0.2f)) { InputKick(); }
		else if (AutoGolpe == TEXT("Esquiva") && Crossed(1.6f, 0.2f)) { Combat->RequestDodge(AutoDodgeIndex++ % 4); }
		else if (AutoGolpe == TEXT("Combo3") || AutoGolpe == TEXT("Combo2E"))
		{
			// 3 cliques seguidos (golpe final de cima) ou 2 cliques + E (estocada final), a cada 4 s.
			if (Crossed(4.f, 0.05f) || Crossed(4.f, 0.62f)) { InputSlash(); InputSlashReleased(); }
			if (Crossed(4.f, 1.22f))
			{
				if (AutoGolpe == TEXT("Combo3")) { InputSlash(); InputSlashReleased(); } else { InputOverhead(); }
			}
		}
		else if (AutoGolpe == TEXT("Sequencia") || AutoGolpe == TEXT("SequenciaMista"))
		{
			// Sequencia longa: um clique por golpe, no golpe ativo (guarda o proximo, como o jogador faz), durante 9 s; descansa 4 s.
			// Mista: alterna corte, de cima e estocada (pares com e sem transicao na referencia).
			const float T = FMath::Fmod(AutoWalkTime, 13.f);
			const EMeleeState S = Combat->GetState();
			static EMeleeState PrevAutoState = EMeleeState::Idle;
			// um clique por golpe, depois de 50% do golpe ativo (a fila aceita a partir de 35%)
			static bool bClickedThisRelease = false;
			if (S != EMeleeState::Release) bClickedThisRelease = false;
			const bool bInRelease = S == EMeleeState::Release && !bClickedThisRelease && Combat->GetStateAlpha() >= 0.5f;
			if (bInRelease) bClickedThisRelease = true;
			const bool bStart = S == EMeleeState::Idle && Crossed(0.5f, 0.05f);
			PrevAutoState = S;
			if (T < 9.f && (bInRelease || bStart))
			{
				const int32 K = AutoDodgeIndex++;
				if (AutoGolpe == TEXT("Sequencia") || K % 3 == 0) { InputSlash(); InputSlashReleased(); }
				else if (K % 3 == 1) { InputOverhead(); }
				else { InputStab(); }
			}
		}
		else if (AutoGolpe == TEXT("Troca"))
		{
			// troca a cada 3 s: arma branca <-> arma de fogo (e volta)
			if (Crossed(6.f, 0.5f)) { InputWeapon1(); }
			if (Crossed(6.f, 3.5f)) { InputWeapon2(); }
		}
		else if (AutoGolpe == TEXT("Pulo"))
		{
			// pula parado a cada 2,5 s (item 5: pernas do pulo da referencia)
			if (Crossed(2.5f, 0.3f)) { Jump(); }
		}
		else if (AutoGolpe == TEXT("CorrerDiag"))
		{
			// corre na diagonal frente-direita 2,5 s, para 1,5 s (item 5)
			const float T = FMath::Fmod(AutoWalkTime, 4.f);
			if (T < 2.5f) { if (!bSprinting) StartSprint(); MoveForward(1.f); MoveRight(1.f); }
			else if (bSprinting) { StopSprint(); }
		}
		else if (AutoGolpe == TEXT("Correr"))
		{
			// corre para a frente 2,5 s (Shift), para 1,5 s
			const float T = FMath::Fmod(AutoWalkTime, 4.f);
			if (T < 2.5f) { if (!bSprinting) StartSprint(); MoveForward(1.f); }
			else if (bSprinting) { StopSprint(); }
		}
		else if (AutoGolpe == TEXT("Defesa"))
		{
			// Segura a defesa (aperta de novo depois de atordoado) e anda para a frente e para tras na frente do bot.
			if (Combat->GetState() == EMeleeState::Idle) { InputParry(); }
			const float T = FMath::Fmod(AutoWalkTime, 3.f);
			if (T < 1.2f) MoveForward(0.6f); else if (T > 1.5f && T < 2.7f) MoveForward(-0.6f);
		}
		else if (AutoGolpe == TEXT("Salto"))
		{
			if (Crossed(2.6f, 0.1f)) { Jump(); }
			if (Crossed(2.6f, 0.32f)) { InputSlash(); InputSlashReleased(); }
		}
		else if (AutoGolpe == TEXT("Correndo"))
		{
			const float T = FMath::Fmod(AutoWalkTime, 4.4f);
			if (T < 1.3f) { if (!bSprinting) StartSprint(); MoveForward(1.f); }
			else { if (bSprinting) StopSprint(); if (T > 1.9f && T < 3.6f) MoveForward(-1.f); }
			if (Crossed(4.4f, 0.95f)) { InputSlash(); InputSlashReleased(); }
		}
	}
	// Teste -EAWCamSegue=N: camera de lado que acompanha o seu soldado a N cm (direita dele, fixa no mundo), olhando o corpo.
	static float CamFollow = -1.f;
	static const bool bCamFollow = FParse::Value(FCommandLine::Get(), TEXT("EAWCamSegue="), CamFollow);
	if (bCamFollow && IsLocallyControlled() && IsPlayerControlled() && GetWorld()->GetTimeSeconds() > 0.3f)
	{
		static TWeakObjectPtr<ACameraActor> FollowCam;
		static FVector FollowSide = FVector::ZeroVector;
		if (!FollowCam.IsValid())
		{
			FollowSide = FVector::CrossProduct(FVector::UpVector, GetActorForwardVector()).GetSafeNormal2D();
			FollowCam = GetWorld()->SpawnActor<ACameraActor>(GetActorLocation(), FRotator::ZeroRotator);
			if (FollowCam.IsValid())
			{
				FollowCam->GetCameraComponent()->SetFieldOfView(60.f);
				if (APlayerController* PC = Cast<APlayerController>(Controller)) PC->SetViewTarget(FollowCam.Get());
			}
		}
		if (FollowCam.IsValid())
		{
			const FVector Look = GetActorLocation() + FVector(0.f, 0.f, -10.f);
			const FVector CamLoc = Look + FollowSide * CamFollow + FVector(0.f, 0.f, 25.f);
			FollowCam->SetActorLocationAndRotation(CamLoc, (Look - CamLoc).Rotation());
		}
	}
	static const bool bDiagMov = FParse::Param(FCommandLine::Get(), TEXT("EAWDiagMov"));
	if (bDiagMov && IsLocallyControlled() && IsPlayerControlled() && bAnimated)
	{
		static FArchive* Csv = nullptr;
		if (!Csv)
		{
			GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Csv = IFileManager::Get().CreateFileWriter(*(FPaths::ProjectLogDir() / TEXT("diagmov.csv")));
			const FString H = TEXT("t,route,speed,vx,vy,yaw,flx,fly,flz,frx,fry,frz,hx,hy,hz,tx,ty,tz,px,py,pz,headx,heady,headz,st,dir\n");
			Csv->Serialize(TCHAR_TO_ANSI(*H), H.Len());
		}
		const FTransform C = GetMesh()->GetComponentTransform();
		auto W = [&](const TCHAR* B) { return GetMesh()->GetSocketLocation(B); };
		auto L = [&](const TCHAR* B) { return C.InverseTransformPosition(GetMesh()->GetSocketLocation(B)); };
		const FVector V = GetActorTransform().InverseTransformVectorNoScale(GetVelocity());
		const FVector FL = W(TEXT("ball_l")), FR = W(TEXT("ball_r")), H = L(TEXT("hand_r")), Tip = L(TEXT("weapon_r_tip")), P = L(TEXT("pelvis")), Hd = L(TEXT("head"));
		const FString Line = FString::Printf(TEXT("%.4f,%.3f,%.1f,%.1f,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d\n"),
			GetWorld()->GetTimeSeconds(), FMath::Fmod(AutoWalkTime, 14.f), GetVelocity().Size2D(), V.X, V.Y, GetActorRotation().Yaw,
			FL.X, FL.Y, FL.Z, FR.X, FR.Y, FR.Z, H.X, H.Y, H.Z, Tip.X, Tip.Y, Tip.Z, P.X, P.Y, P.Z, Hd.X, Hd.Y, Hd.Z, (int32)Combat->GetState(), (int32)Combat->GetDirection());
		Csv->Serialize(TCHAR_TO_ANSI(*Line), Line.Len());
		Csv->Flush();
	}

	ComposeMoveInput();
	// Defesa segurada com a baioneta: a pose acompanha o golpe que vem (alta para golpe de cima, de lado para cortes/estocadas).
	if (bAnimated && CurrentWeapon == EEAWWeapon::Mosquete && bBayonet && Combat->IsBlocking())
	{
		UAnimSequence* A = nullptr; UAnimSequence* AFP = nullptr;
		if (ChooseMusketParry(A, AFP, true) && A && A != LastParryAnim)
		{
			LastParryAnim = A; LastParryAnimFP = AFP;
			PlaySegment(A, 8.f / 30.f, 9.f / 30.f, 0.12f, false, AFP);   // troca suave para a nova pose de defesa
		}
	}
	ApplyMovementSpeed();
	UpdateFeel(DeltaSeconds);
	UpdateFirearmView(DeltaSeconds);
	UpdateBodyTurn(DeltaSeconds);
	UpdatePickup(DeltaSeconds);
	UpdateCharge();
	// Bracos de 1a pessoa: o trecho sem laco para no fim (antes seguia tocando o resto da animacao - ex.: a carga do
	// golpe especial voltava sozinha para a guarda depois de ~1 s).
	if (bFirstPersonActive && !bFPSegLoop && FirstPersonMesh->GetPlayRate() > 0.f && FirstPersonMesh->GetPosition() >= FPSegEnd)
	{
		FirstPersonMesh->SetPosition(FPSegEnd, false);
		FirstPersonMesh->SetPlayRate(0.f);
	}

	if (IsLocallyControlled() && IsPlayerControlled())
	{
		DrawDebugHud();
	}
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

void AEAWCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
#if !UE_BUILD_SHIPPING
	// Teclas de teste da fase 1 (pedido do usuario): bala de canhao saindo de um cubo contra o soldado mais perto.
	PlayerInputComponent->BindAction("TesteCanhaoPernaE", IE_Pressed, this, &AEAWCharacter::TesteCanhaoPernaE);   // G
	PlayerInputComponent->BindAction("TesteCanhaoPernaD", IE_Pressed, this, &AEAWCharacter::TesteCanhaoPernaD);   // H
	PlayerInputComponent->BindAction("TesteCanhaoBracoE", IE_Pressed, this, &AEAWCharacter::TesteCanhaoBracoE);   // J
	PlayerInputComponent->BindAction("TesteCanhaoBracoD", IE_Pressed, this, &AEAWCharacter::TesteCanhaoBracoD);   // K
	PlayerInputComponent->BindAction("TesteCanhaoCabeca", IE_Pressed, this, &AEAWCharacter::TesteCanhaoCabeca);   // L
	PlayerInputComponent->BindAction("TesteCanhaoTronco", IE_Pressed, this, &AEAWCharacter::TesteCanhaoTronco);   // Ç (ABNT2)
#endif

	PlayerInputComponent->BindAxis("MoveForward", this, &AEAWCharacter::MoveForward);
	PlayerInputComponent->BindAxis("MoveRight", this, &AEAWCharacter::MoveRight);
	PlayerInputComponent->BindAxis("Turn", this, &AEAWCharacter::TurnInput);
	PlayerInputComponent->BindAxis("LookUp", this, &AEAWCharacter::LookUpInput);

	PlayerInputComponent->BindAction("Jump", IE_Pressed, this, &AEAWCharacter::InputJump);
	PlayerInputComponent->BindAction("Crouch", IE_Pressed, this, &AEAWCharacter::InputCrouch);
	PlayerInputComponent->BindAction("Kick", IE_Pressed, this, &AEAWCharacter::InputKick);
	PlayerInputComponent->BindAction("Jump", IE_Released, this, &ACharacter::StopJumping);
	PlayerInputComponent->BindAction("Sprint", IE_Pressed, this, &AEAWCharacter::StartSprint);
	PlayerInputComponent->BindAction("Sprint", IE_Released, this, &AEAWCharacter::StopSprint);

	PlayerInputComponent->BindAction("AttackSlash", IE_Pressed, this, &AEAWCharacter::InputSlash);
	PlayerInputComponent->BindAction("AttackSlash", IE_Released, this, &AEAWCharacter::InputSlashReleased);
	PlayerInputComponent->BindAction("AttackOverhead", IE_Pressed, this, &AEAWCharacter::InputOverhead);
	PlayerInputComponent->BindAction("AttackStab", IE_Pressed, this, &AEAWCharacter::InputStab);
	PlayerInputComponent->BindAction("Parry", IE_Pressed, this, &AEAWCharacter::InputParry);
	PlayerInputComponent->BindAction("Parry", IE_Released, this, &AEAWCharacter::InputAimReleased);
	PlayerInputComponent->BindAction("Reload", IE_Pressed, this, &AEAWCharacter::InputReload);
	PlayerInputComponent->BindAction("ToggleMelee", IE_Pressed, this, &AEAWCharacter::InputToggleMelee);
	PlayerInputComponent->BindAction("Weapon1", IE_Pressed, this, &AEAWCharacter::InputWeapon1);
	PlayerInputComponent->BindAction("Weapon2", IE_Pressed, this, &AEAWCharacter::InputWeapon2);
	PlayerInputComponent->BindAction("Weapon3", IE_Pressed, this, &AEAWCharacter::InputWeapon3);
	PlayerInputComponent->BindAction("Dodge", IE_Pressed, this, &AEAWCharacter::InputDodge);
	PlayerInputComponent->BindAction("Interact", IE_Pressed, this, &AEAWCharacter::InputInteractPressed);
	PlayerInputComponent->BindAction("Interact", IE_Released, this, &AEAWCharacter::InputInteractReleased);
	PlayerInputComponent->BindAction("Feint", IE_Pressed, this, &AEAWCharacter::InputFeint);
	PlayerInputComponent->BindAction("ToggleHitboxes", IE_Pressed, this, &AEAWCharacter::InputToggleHitboxes);
	PlayerInputComponent->BindAction("SpawnBot", IE_Pressed, this, &AEAWCharacter::InputSpawnBot);
}

void AEAWCharacter::MoveForward(float Value)
{
	if (Value != 0.f && Wounds->CanFight())
	{
		// Frente = para onde a camera olha (o corpo vira atras). Para tras e mais lento.
		AxisForward = FMath::Clamp(AxisForward + Value, -1.f, 1.f);   // a direcao e montada no Tick (ComposeMoveInput)
	}
}

void AEAWCharacter::MoveRight(float Value)
{
	if (Value != 0.f && Wounds->CanFight())
	{
		AxisRight = FMath::Clamp(AxisRight + Value, -1.f, 1.f);
	}
}

void AEAWCharacter::ComposeMoveInput()
{
	// Frente/tras + lados viram UMA direcao, com velocidade da elipse (frente 1, lado SideSpeedScale, tras BackSpeedScale).
	// Antes cada tecla somava e o limite cortava depois: na diagonal para tras andava ~300 cm/s (mais que para tras, 195).
	const FVector2D In(AxisForward, AxisRight);
	AxisForward = AxisRight = 0.f;
	const float Mag = FMath::Min(1.f, In.Size());
	if (Mag < KINDA_SMALL_NUMBER)
	{
		return;
	}
	const FVector2D D = In / In.Size();
	const float A = D.X >= 0.f ? 1.f : BackSpeedScale;
	const float Scale = 1.f / FMath::Sqrt(FMath::Square(D.X / A) + FMath::Square(D.Y / SideSpeedScale));
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(Yaw.RotateVector(FVector(D.X, D.Y, 0.f)), Scale * Mag);
}

bool AEAWCharacter::CanCrouchWithWeapon() const
{
	// 2026-11-26: so armas de fogo. Item 5 (2026-11-30): a referencia agacha com todas as armas (crouchidle/crouchrun) -> todas.
	return Wounds->CanFight() && !IsSwitching();
}

void AEAWCharacter::InputCrouch()
{
	if (bIsCrouched) { UnCrouch(); return; }
	if (CanCrouchWithWeapon() && !bSprinting && !GetCharacterMovement()->IsFalling())
	{
		Crouch();
	}
}

static const TCHAR* RoleName(const AActor* A)
{
	return A->HasAuthority() ? TEXT("servidor") : A->GetLocalRole() == ROLE_AutonomousProxy ? TEXT("dono") : TEXT("outro cliente");
}
void AEAWCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	UE_LOG(LogEAWCombat, Log, TEXT("%s agachou (%s)"), *GetName(), RoleName(this));
}
void AEAWCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	UE_LOG(LogEAWCombat, Log, TEXT("%s levantou (%s)"), *GetName(), RoleName(this));
}

void AEAWCharacter::InputKick()
{
	if (UsesMeleeInput() && !IsSwitching()) Combat->RequestAttack(EAttackDirection::Kick);
}

void AEAWCharacter::InputJump()
{
	if (bIsCrouched) { UnCrouch(); return; }   // agachado: o espaco so levanta
	Jump();
}

void AEAWCharacter::StartSprint()
{
	bSprinting = true;
	if (bIsCrouched) { UnCrouch(); }
	if (IsFirearmWeapon(CurrentWeapon) && Firearm->IsBusy())
	{
		Firearm->RequestCancel();   // correr larga a mira e a recarga
	}
	if (!HasAuthority())
	{
		ServerSetSprint(true);
	}
}

void AEAWCharacter::StopSprint()
{
	bSprinting = false;
	if (!HasAuthority())
	{
		ServerSetSprint(false);
	}
}

bool AEAWCharacter::ServerSetSprint_Validate(bool bNewSprint) { return true; }
void AEAWCharacter::ServerSetSprint_Implementation(bool bNewSprint) { bSprinting = bNewSprint; }

// Com o mosquete em modo de tiro: botao esquerdo dispara, direito (segurar) mira, R recarrega.
// Tecla X: alterna entre tiro e combate com o mosquete (baioneta/coronha). 1 = mosquete, 2 = sabre.
void AEAWCharacter::InputSlash()
{
	if (IsSwitching()) return;
	if (UsingMusketFire()) { Firearm->RequestFire(); return; }
	if (!UsesMeleeInput()) return;
	// No ar: golpe de salto. Correndo (Shift, ja em velocidade de corrida): golpe correndo.
	if (GetCharacterMovement()->IsFalling())
	{
		Combat->RequestAttack(EAttackDirection::Jump);
		return;
	}
	if (bSprinting && GetVelocity().Size2D() > 380.f)
	{
		Combat->RequestAttack(EAttackDirection::Sprint);
		return;
	}
	// Andando para a frente (W) e em guarda: comeca a carregar o golpe especial; soltar antes de 3 s vira o corte normal.
	bAttackHeld = true;
	const EMeleeState S = Combat->GetState();
	// Em recarga (1 minuto depois de cada especial): W + clique vira o golpe normal.
	if (GetInputAxisValue(TEXT("MoveForward")) > 0.5f && (S == EMeleeState::Idle || S == EMeleeState::Recovery) && Combat->GetSpecialCooldownLeft() <= 0.f
		&& Combat->HasSpecial())
	{
		Combat->RequestChargeStart();
		return;
	}
	Combat->RequestSlash();
}
void AEAWCharacter::InputSlashReleased()
{
	bAttackHeld = false;
	if (Combat->IsCharging())
	{
		// Soltou antes da carga completa (ou sem W): corte normal.
		const EAttackDirection Dir = Combat->PeekNextSlash();
		Combat->ConsumeNextSlash();
		Combat->RequestChargeRelease(false, Dir);
	}
}
void AEAWCharacter::UpdateCharge()
{
	if (!IsLocallyControlled() || !IsPlayerControlled() || !Combat->IsCharging())
	{
		return;
	}
	// Carga completa + W apertado = solta o golpe especial.
	if (bAttackHeld && Combat->GetChargeAlpha() >= 1.f && GetInputAxisValue(TEXT("MoveForward")) > 0.5f)
	{
		Combat->RequestChargeRelease(true, EAttackDirection::Special);
	}
}
void AEAWCharacter::InputOverhead() { if (UsesMeleeInput() && !IsSwitching()) Combat->RequestAttack(EAttackDirection::Overhead); }
void AEAWCharacter::InputStab()     { if (UsesMeleeInput() && !IsSwitching()) Combat->RequestAttack(EAttackDirection::Stab); }
void AEAWCharacter::InputParry()
{
	if (UsingMusketFire()) { Firearm->RequestAim(true); return; }
	if (UsesMeleeInput()) { Combat->RequestParry(); Combat->RequestBlockHold(true); }
}
void AEAWCharacter::InputAimReleased()
{
	if (UsingMusketFire()) Firearm->RequestAim(false);
	else if (UsesMeleeInput()) Combat->RequestBlockHold(false);   // soltou a defesa
}
void AEAWCharacter::InputFeint()    { if (UsesMeleeInput()) Combat->RequestFeint(); }
void AEAWCharacter::InputReload()   { if (UsingMusketFire()) Firearm->RequestReload(); }
void AEAWCharacter::InputToggleMelee()
{
	if (CurrentWeapon == EEAWWeapon::Mosquete)
	{
		Firearm->RequestCancel();
		ServerSetBayonet(!bBayonet);
	}
}
// 1 = arma de fogo, 2 = arma de corpo a corpo (o soldado so carrega duas).
void AEAWCharacter::InputWeapon1() { ServerEquip(PrimaryWeapon); }
void AEAWCharacter::InputWeapon2() { ServerEquip(SecondaryWeapon); }
void AEAWCharacter::InputWeapon3() { ServerEquip(EEAWWeapon::Desarmado); }
void AEAWCharacter::InputDodge()
{
	if (!UsesMeleeInput() || IsSwitching() || GetCharacterMovement()->IsFalling())
	{
		return;
	}
	// Para o lado em que esta andando (W/S/A/D); parado, para tras.
	const float F = GetInputAxisValue(TEXT("MoveForward")), R = GetInputAxisValue(TEXT("MoveRight"));
	uint8 Dir = EAWLado::Tras;
	if (FMath::Abs(R) > FMath::Abs(F) && FMath::Abs(R) > 0.3f) Dir = R > 0.f ? EAWLado::Dir : EAWLado::Esq;
	else if (F > 0.3f) Dir = EAWLado::Frente;
	Combat->RequestDodge(Dir);
}
void AEAWCharacter::ServerEquip_Implementation(EEAWWeapon NewWeapon)
{
	// So troca entre as duas que carrega.
	if ((NewWeapon == PrimaryWeapon || NewWeapon == SecondaryWeapon || NewWeapon == EEAWWeapon::Desarmado) && NewWeapon != CurrentWeapon && Wounds->CanFight()
		&& !bSwitchPending)
	{
		// Como a referencia: primeiro guarda a arma atual (todos veem), e so quando ela saiu da mao troca e saca a nova.
		UAnimSequence* PutAway = CombatAnim(FamilyPrefix() + TEXT("Guardar"), false);   // mosquete: pela lanca da referencia
		if (!PutAway)
		{
			EquipWeapon(NewWeapon);   // arma de fogo / punhos: sem animacao de guardar na referencia
			return;
		}
		Combat->ResetCombat();
		PendingWeapon = NewWeapon;
		bSwitchPending = true;
		OnRep_SwitchPending();
		TWeakObjectPtr<AEAWCharacter> Self(this);
		GetWorldTimerManager().SetTimer(SwitchTimer, FTimerDelegate::CreateLambda([Self]()
		{
			if (Self.IsValid())
			{
				Self->bSwitchPending = false;
				Self->EquipWeapon(Self->PendingWeapon);
			}
		}), PutAway->SequenceLength * 0.85f, false);
	}
}

bool AEAWCharacter::IsSwitching() const
{
	return SwitchDip > 0.25f || bSwitchPending || (GetWorld() && GetWorld()->GetTimeSeconds() < SwitchBusyUntil);
}

void AEAWCharacter::OnRep_SwitchPending()
{
	if (bSwitchPending)
	{
		PlaySwitchAnim(true);
	}
}

void AEAWCharacter::PlaySwitchAnim(bool bPutAway)
{
	const FString Name = FamilyPrefix() + (bPutAway ? TEXT("Guardar") : TEXT("Sacar"));
	UAnimSequence* A = CombatAnim(Name, false);
	UAnimSequence* AFP = CombatAnim(Name, true);
	if (!A)
	{
		return;
	}
	if (bPutAway)
	{
		PlaySegment(A, 0.f, A->SequenceLength, A->SequenceLength, false, AFP);   // fica no fim (arma fora da mao) ate trocar
	}
	else if (IsFirearmWeapon(CurrentWeapon))
	{
		// arma de fogo: saca e devolve o controle da animacao ao sistema de tiro
		SwitchBusyUntil = GetWorld()->GetTimeSeconds() + A->SequenceLength * 0.8f;
		PlaySegment(A, 0.f, A->SequenceLength, A->SequenceLength, false, AFP);
		TWeakObjectPtr<AEAWCharacter> Self(this);
		GetWorldTimerManager().SetTimer(ReactionTimer, FTimerDelegate::CreateLambda([Self]()
		{
			if (Self.IsValid() && IsFirearmWeapon(Self->CurrentWeapon)) Self->HandleFirearmState(Self->Firearm->GetState(), Self->Firearm->GetStage());
		}), A->SequenceLength, false);
	}
	else
	{
		SwitchBusyUntil = GetWorld()->GetTimeSeconds() + A->SequenceLength * 0.8f;
		PlayReactionThenBase(A, AFP, A->SequenceLength);   // saca e volta para a guarda
	}
}
void AEAWCharacter::ServerSetBayonet_Implementation(bool bNew)
{
	bBayonet = bNew;
	OnRep_Weapon();
	UE_LOG(LogEAWCombat, Log, TEXT("%s mosquete: %s"), *GetName(), bBayonet ? TEXT("combate (baioneta)") : TEXT("tiro"));
}

void AEAWCharacter::InputToggleHitboxes()
{
	// Afeta so a visualizacao local de todos os soldados.
	for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
	{
		It->bShowHitboxes = !It->bShowHitboxes;
		for (UCapsuleComponent* Hitbox : It->Hitboxes)
		{
			Hitbox->SetHiddenInGame(!It->bShowHitboxes);
		}
	}
}

void AEAWCharacter::InputSpawnBot()
{
	ServerSpawnBot();
}

bool AEAWCharacter::ServerSpawnBot_Validate() { return true; }
void AEAWCharacter::ServerSpawnBot_Implementation()
{
	if (AEAWGameMode* GameMode = GetWorld()->GetAuthGameMode<AEAWGameMode>())
	{
		GameMode->SpawnBotNear(this);
	}
}

void AEAWCharacter::EAWReset()
{
	ServerResetAll();
}

void AEAWCharacter::SetShowHitboxes(bool bShow)
{
	bShowHitboxes = bShow;
	for (UCapsuleComponent* Hitbox : Hitboxes)
	{
		Hitbox->SetHiddenInGame(!bShow);
	}
}

void AEAWCharacter::EAWBot()
{
	ServerSpawnBot();
}

bool AEAWCharacter::ServerResetAll_Validate() { return true; }
void AEAWCharacter::ServerResetAll_Implementation()
{
	for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
	{
		It->ResetSoldier();
	}
}

// ---------------------------------------------------------------------------
// Ferimentos e movimento
// ---------------------------------------------------------------------------

void AEAWCharacter::ApplyMovementSpeed()
{
	// Atacando nao se corre: o corpo esta comprometido com o golpe.
	float CombatMult = 1.f;
	bool bBusy = false;
	const bool bSprintAttack = Combat->GetDirection() == EAttackDirection::Sprint;
	// Freada: macia (~0,15 s) andando/parando; nos golpes, a antiga (forte), porque a investida de cada golpe - e a do golpe
	// especial, que nao pode mudar - foi medida com ela (com a macia o especial passava do alvo e trombava nele).
	{
		const EMeleeState St = Combat->GetState();
		const bool bLunging = St == EMeleeState::Windup || St == EMeleeState::Release || St == EMeleeState::Recovery || St == EMeleeState::Stunned;
		UCharacterMovementComponent* Move = GetCharacterMovement();
		Move->bUseSeparateBrakingFriction = !bLunging;   // golpes: exatamente como antes (atrito do chao na freada)
		Move->BrakingFriction = 2.f;
		Move->BrakingDecelerationWalking = bLunging ? 1600.f : 1150.f;
	}
	switch (Combat->GetState())
	{
	case EMeleeState::Windup:   CombatMult = bSprintAttack ? 1.f : 0.65f; bBusy = !bSprintAttack; break;
	case EMeleeState::Release:  CombatMult = bSprintAttack ? 0.9f : 0.45f; bBusy = !bSprintAttack; break;
	case EMeleeState::Recovery: CombatMult = 0.7f;  bBusy = true; break;
	case EMeleeState::Parry:    CombatMult = 0.7f;  bBusy = true; break;
	case EMeleeState::Block:    CombatMult = 0.6f;  bBusy = true; break;   // defendendo: anda devagar, sem correr
	case EMeleeState::Stunned:  CombatMult = 0.35f; bBusy = true; break;
	default: break;
	}
	// Mosquete de 4,6 kg: no ombro anda devagar; carregando, quase parado; nunca corre ocupado.
	float WeightMult = CurrentWeapon == EEAWWeapon::Faca ? 1.03f : CurrentWeapon == EEAWWeapon::Machado ? 0.98f : 1.f;
	if (IsFirearmWeapon(CurrentWeapon))
	{
		WeightMult = 0.95f;
		switch (Firearm->GetState())
		{
		case EFirearmState::Raising: case EFirearmState::Aiming: case EFirearmState::Firing:
			CombatMult = Firearm->Config.AimMoveSpeedMult; bBusy = true; break;
		case EFirearmState::Reloading:
			CombatMult = Firearm->Config.ReloadMoveSpeedMult; bBusy = true; break;
		case EFirearmState::Lowering:
			CombatMult = 0.7f; bBusy = true; break;
		default: break;
		}
	}
	const float Base = (bSprinting && !bBusy) ? SprintSpeed * (CurrentWeapon == EEAWWeapon::Mosquete ? 0.92f : 1.f) : WalkSpeed;
	GetCharacterMovement()->MaxWalkSpeed = Base * Wounds->GetMoveSpeedMultiplier() * CombatMult * WeightMult;
	GetCharacterMovement()->MaxWalkSpeedCrouched = CrouchSpeed * Wounds->GetMoveSpeedMultiplier() * FMath::Max(0.5f, CombatMult) * WeightMult;
}

// ---------------------------------------------------------------------------
// Peso e fisica
// ---------------------------------------------------------------------------

void AEAWCharacter::TurnInput(float Value)
{
	// Giro limitado durante o golpe (como no Chivalry): nao da para "arrastar" o golpe girando o mouse a vontade.
	float Cap = 0.f;
	switch (Combat->GetState())
	{
	case EMeleeState::Windup:  Cap = TurnCapWindup; break;
	case EMeleeState::Release: Cap = TurnCapRelease; break;
	default: break;
	}
	if (UsingMusketFire() && AimAlpha > 0.5f)
	{
		Cap = Firearm->Config.AimTurnCap;   // peso do mosquete no ombro
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (Cap > 0.f && PC && GetWorld())
	{
		const float Scale = FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(PC->InputYawScale));
		const float MaxDeg = Cap * GetWorld()->GetDeltaSeconds();
		Value = FMath::Clamp(Value * Scale, -MaxDeg, MaxDeg) / Scale;
	}
	AddControllerYawInput(Value);
}

void AEAWCharacter::LookUpInput(float Value)
{
	float Cap = 0.f;
	switch (Combat->GetState())
	{
	case EMeleeState::Windup:  Cap = TurnCapWindup; break;
	case EMeleeState::Release: Cap = TurnCapRelease; break;
	default: break;
	}
	if (UsingMusketFire() && AimAlpha > 0.5f)
	{
		Cap = Firearm->Config.AimTurnCap;
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (Cap > 0.f && PC && GetWorld())
	{
		const float Scale = FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(PC->InputPitchScale));
		const float MaxDeg = Cap * GetWorld()->GetDeltaSeconds();
		Value = FMath::Clamp(Value * Scale, -MaxDeg, MaxDeg) / Scale;
	}
	AddControllerPitchInput(Value);
}

void AEAWCharacter::HitStop(AActor* Actor, float Seconds)
{
	if (!Actor || !Actor->GetWorld())
	{
		return;
	}
	// "Trava" curta no impacto: a animacao quase para por alguns centesimos de segundo.
	Actor->CustomTimeDilation = 0.05f;
	TWeakObjectPtr<AActor> Weak(Actor);
	FTimerHandle Handle;
	Actor->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak]()
	{
		if (Weak.IsValid())
		{
			Weak->CustomTimeDilation = 1.f;
		}
	}), Seconds, false);
}

void AEAWCharacter::PlaySpecialHitEffects(AEAWCharacter* Other, const FVector& Location, const FVector& Dir)
{
	// A lamina atravessa: respingo de volta na entrada, e pelas costas um jorro longo que perde forca em ~1,6 s.
	const FVector D = Dir.GetSafeNormal();
	const FVector Exit = Location + D * 28.f;
	AEAWBloodFX::Burst(GetWorld(), Location, -D + FVector(0.f, 0.f, 0.35f), 16, 260.f, Other);
	AEAWBloodFX::Burst(GetWorld(), Exit, D + FVector(0.f, 0.f, 0.15f), 34, 620.f, Other);
	const FName Bone = Other->GetMesh()->FindClosestBone(Location);
	AEAWBloodFX::Jet(GetWorld(), Other->GetMesh(), Bone != NAME_None ? Bone : FName(TEXT("spine_03")), Exit, (D + FVector(0.f, 0.f, 0.2f)).GetSafeNormal(),
		1.6f, 420.f, 720.f, false);
	HitStop(this, 0.12f);
	AddTrauma(0.5f);
	UE_LOG(LogEAWCombat, Log, TEXT("%s: golpe especial atravessou %s (osso %s)"), *GetName(), *Other->GetName(), *Bone.ToString());
}

void AEAWCharacter::HandleImpact(FVector Location, EBodyRegion Region, bool bParried, AActor* Victim)
{
	// Chamado em todas as maquinas (multicast) no atacante.
	AEAWCharacter* Other = Cast<AEAWCharacter>(Victim);
	const FVector Dir = Other ? (Other->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	const float StopTime = bParried ? 0.09f : 0.07f;
	HitStop(this, StopTime);
	if (Other && !bParried && Combat->GetDirection() == EAttackDirection::Special)
	{
		PlaySpecialHitEffects(Other, Location, Dir);
		Other->NoteHit(Region, Location, Dir);
	}
	else if (Other && !bParried)
	{
		// Borrifo na direcao do golpe (mais forte na cabeca/pescoco).
		const bool bVital = Region == EBodyRegion::Head || Region == EBodyRegion::Neck;
		const bool bFistHit = CurrentWeapon == EEAWWeapon::Desarmado;   // soco: pouco sangue e nunca arranca membro
		AEAWBloodFX::Burst(GetWorld(), Location, Dir + FVector(0.f, 0.f, 0.25f), bFistHit ? 4 : bVital ? 40 : 25, bFistHit ? 160.f : bVital ? 420.f : 330.f, Other);
		const bool bBlunt = bFistHit || Combat->GetDirection() == EAttackDirection::Kick || (CurrentWeapon == EEAWWeapon::Mosquete && !bBayonet);
		Other->bLastHitBlunt = bBlunt;
		if (!bBlunt)
		{
			// marca no corpo: talho (corte) ou furo largo (estocada)
			const EAttackDirection AD = Combat->GetDirection();
			Other->AddWoundMark(Location, Dir, NAME_None, AD == EAttackDirection::Stab ? 2
				: (AD == EAttackDirection::Overhead || AD == EAttackDirection::Jump || AD == EAttackDirection::Sprint) ? 3 : 1);
		}
		// Regras do corte (decisao do usuario, 2026-11-30, como a referencia):
		// - perna: so sabre e machado, e so golpe de corte (estocada e chute nunca cortam);
		// - baioneta: golpes do tronco para cima (tronco, garganta, cabeca) e nao arranca membro (estocada, como a referencia).
		const EAttackDirection AtkDir = Combat->GetDirection();
		const bool bCutWeapon = CurrentWeapon == EEAWWeapon::Sabre || CurrentWeapon == EEAWWeapon::Machado;
		const bool bLegOk = bCutWeapon && AtkDir != EAttackDirection::Stab && AtkDir != EAttackDirection::Kick;
		const bool bArmOk = CurrentWeapon != EEAWWeapon::Mosquete;
		// Fase 1 (2026-11-30): espadada/machadada na cabeca (golpe de corte, nao estocada) mata e esfacela a cabeca.
		if (Region == EBodyRegion::Head && bCutWeapon && AtkDir != EAttackDirection::Stab && AtkDir != EAttackDirection::Kick)
		{
			Other->ApplyGore(Gore_ShatterHead, TEXT("head"), Location, Dir, 900.f);
		}
		else
		{
			Other->NoteHit(Region, Location, Dir, !bFistHit, bArmOk, bLegOk);
		}
	}
	if (Other && !Other->Wounds->CanFight())
	{
		// Quem cai nao recebe trava nem empurrao: o ragdoll cuida da queda (evita o corpo "voar").
		AddTrauma(0.3f);
		return;
	}
	if (Other)
	{
		HitStop(Other, StopTime);
		const float Strength = bParried ? 0.6f : (Region == EBodyRegion::Head || Region == EBodyRegion::Neck ? 1.f : 0.75f);
		Other->ReactToHit(Dir, bParried, Strength);
	}
	if (bParried)
	{
		// As laminas se repelem: o atacante tambem recua e sente o tranco.
		ReactToHit(-Dir, true, 0.5f);
	}
	else
	{
		AddTrauma(0.25f);   // quem acerta sente o impacto na mao/camera
	}
}

void AEAWCharacter::ReactToHit(const FVector& Dir, bool bParried, float Strength)
{
	LastHitDir = Dir;
	AddTrauma(bParried ? 0.35f : 0.6f * Strength);
	if (!bParried && IsLocallyControlled())
	{
		DamageFlash = FMath::Min(1.f, DamageFlash + 0.6f * Strength);
	}
	if (!Wounds->CanFight())
	{
		return;
	}
	if (HasAuthority() || IsLocallyControlled())
	{
		LaunchCharacter(Dir * (bParried ? 180.f : 260.f * Strength), true, false);
	}
	if (bParried || !bAnimated || !Wounds->CanFight() || GetMesh()->IsSimulatingPhysics())
	{
		return;
	}
	// Tronco vira fisica por um instante e e jogado na direcao do golpe; depois volta a animacao.
	GetMesh()->SetAllBodiesBelowSimulatePhysics(TEXT("spine_01"), true, true);
	GetMesh()->SetAllBodiesBelowPhysicsBlendWeight(TEXT("spine_01"), 0.75f, false, true);
	GetMesh()->AddImpulseToAllBodiesBelow((Dir * 320.f + FVector(0.f, 0.f, 40.f)) * Strength, TEXT("spine_02"), true, true);
	HitReactAlpha = 1.f;
}

void AEAWCharacter::UpdateFeel(float Dt)
{
	// Fisica do tronco volta para a animacao em ~0,35 s.
	if (HitReactAlpha > 0.f)
	{
		HitReactAlpha = FMath::Max(0.f, HitReactAlpha - Dt / 0.35f);
		if (!GetMesh()->IsSimulatingPhysics())   // ragdoll completo nao e mexido aqui
		{
			GetMesh()->SetAllBodiesBelowPhysicsBlendWeight(TEXT("spine_01"), 0.75f * HitReactAlpha, false, true);
			if (HitReactAlpha <= 0.f)
			{
				GetMesh()->SetAllBodiesBelowSimulatePhysics(TEXT("spine_01"), false, true);
			}
		}
	}
	// Tremor de camera (so no dono): forte e curto, cai sozinho.
	Trauma = FMath::Max(0.f, Trauma - Dt * 1.6f);
	DamageFlash = FMath::Max(0.f, DamageFlash - Dt * 1.4f);
	ScreenGoreAge += Dt;
	// Agonia animada: terminada a queda, o laco se contorcendo (comeca onde a queda termina); morto -> corpo mole.
	if (bAnimDying && !bLimp && DeathAnimKind == Death_Agonia)
	{
		if (!bAgonyLoop && AnimAgoniaLaco && AnimAgoniaQueda && GetWorld()->GetTimeSeconds() - AnimDeathStart >= AnimAgoniaQueda->SequenceLength - 0.03f)
		{
			bAgonyLoop = true;
			GetMesh()->PlayAnimation(AnimAgoniaLaco, true);
		}
		if (Wounds && Wounds->GetLife() == EWoundLife::Dead)
		{
			GoLimp();
		}
	}
	// Agonia (todas as maquinas): caido, se contorce cada vez mais fraco (empurroes curtos nas maos, cabeca e pes).
	if (bAnimated && Wounds && Wounds->GetLife() == EWoundLife::Incapacitated && Wounds->bUseHealthPool && GetMesh()->IsSimulatingPhysics())
	{
		AgonyTime += Dt;
		AgonyNext -= Dt;
		if (AgonyNext <= 0.f && AgonyTime < 10.f)
		{
			AgonyNext = FMath::FRandRange(0.35f, 0.9f) + AgonyTime * 0.06f;
			const float K = FMath::Lerp(1.f, 0.25f, AgonyTime / 10.f);
			static const TCHAR* Partes[] = { TEXT("hand_l"), TEXT("hand_r"), TEXT("head"), TEXT("foot_l"), TEXT("foot_r"), TEXT("spine_03") };
			const FName B = Partes[FMath::RandRange(0, 5)];
			if (!HiddenBones.Contains(B) && GetMesh()->GetBodyInstance(B))
			{
				GetMesh()->AddImpulse((FMath::VRand() * 120.f + FVector(0.f, 0.f, 90.f)) * K, B, true);
			}
		}
	}
	else
	{
		AgonyTime = 0.f;
	}
	if (ScreenGoreAge > ScreenGoreLife && ScreenSplats.Num() > 0) ScreenSplats.Reset();
	if (bFirstPersonActive)
	{
		ShakeTime += Dt;
		const float S = Trauma * Trauma;
		const FRotator Shake(
			S * 6.f * FMath::PerlinNoise1D(ShakeTime * 23.f),
			S * 5.f * FMath::PerlinNoise1D(ShakeTime * 23.f + 50.f),
			S * 8.f * FMath::PerlinNoise1D(ShakeTime * 23.f + 100.f));
		Camera->SetRelativeRotation(Shake + CamBob);
	}
}

void AEAWCharacter::HandleWounded(EBodyRegion Region, float Damage, EWoundLife NewLife)
{
	// Agonia (membro arrancado): queda + se contorcendo no chao, animado (o valor replica junto com o estado).
	if (HasAuthority() && Wounds->IsAgonizing() && DeathAnimKind == 0 && bAnimated && AnimAgoniaQueda && !bAnimDying
		&& !GetMesh()->IsSimulatingPhysics())
	{
		DeathAnimKind = Death_Agonia;
	}
	if (NewLife == EWoundLife::Dead && DeathAnimKind == Death_Agonia)
	{
		GoLimp();
	}
	if (!Wounds->CanFight())
	{
		if (HasAuthority())
		{
			Combat->ForceIncapacitated();
		}
		GetCharacterMovement()->DisableMovement();
	}
	else if (GetCharacterMovement()->MovementMode == MOVE_None)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	ApplyLifeVisuals();
}

void AEAWCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	// O jogador possui o soldado depois do BeginPlay; e aqui que sabemos que ele e "nosso".
	if (bAnimated && IsLocallyControlled())
	{
		SetupFirstPerson();
	}
}

void AEAWCharacter::SetupFirstPerson()
{
	if (bFirstPersonActive || !FirstPersonMesh->SkeletalMesh)
	{
		return;
	}
	bFirstPersonActive = true;

	// Ajustes de teste pela linha de comando.
	const TCHAR* Cmd = FCommandLine::Get();
	FParse::Value(Cmd, TEXT("EAWFPPitch="), FPPitch);
	FParse::Value(Cmd, TEXT("EAWFPX="), FPOffset.X);
	FParse::Value(Cmd, TEXT("EAWFPY="), FPOffset.Y);
	FParse::Value(Cmd, TEXT("EAWFPZ="), FPOffset.Z);
	FParse::Value(Cmd, TEXT("EAWFPFov="), FPFieldOfView);

	ApplyFirstPersonLayout();

	FirstPersonMesh->SetVisibility(true);
	FirstPersonMesh->SetComponentTickEnabled(true);
	FirstPersonMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	FirstPersonMesh->HideBoneByName(TEXT("neck_01"), EPhysBodyOp::PBO_None);   // cabeca e pescoco
	FirstPersonMesh->HideBoneByName(TEXT("thigh_l"), EPhysBodyOp::PBO_None);
	FirstPersonMesh->HideBoneByName(TEXT("thigh_r"), EPhysBodyOp::PBO_None);

	// O dono nao ve o proprio corpo inteiro, mas continua vendo a sombra dele.
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->bCastHiddenShadow = true;
	Camera->SetFieldOfView(FPFieldOfView);

	ApplyWeaponVisuals();
	UE_LOG(LogEAWCombat, Log, TEXT("%s 1a pessoa: pitch=%.1f offset=%s fov=%.0f"), *GetName(), FPPitch, *FPOffset.ToString(), FPFieldOfView);
}

void AEAWCharacter::PlaySegment(UAnimSequence* Anim, float Start, float End, float Duration, bool bLoop, UAnimSequence* FPAnim)
{
	if (!Anim)
	{
		return;
	}
	const float Rate = Duration > KINDA_SMALL_NUMBER ? (End - Start) / Duration : 1.f;
	UE_LOG(LogEAWCombat, Verbose, TEXT("%s toca %s [%.2f-%.2f] em %.2f s"), *GetName(), *Anim->GetName(), Start, End, Duration);
	auto Play = [&](USkeletalMeshComponent* SkMesh, UAnimSequence* A)
	{
		SkMesh->PlayAnimation(A, bLoop);
		SkMesh->SetPosition(Start, false);
		SkMesh->SetPlayRate(Rate);
	};
	if (UEAWAnimInstance* AnimLayers = Cast<UEAWAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		AnimLayers->SetCombatSegment(Anim, Start, End, Duration, bLoop, bSegmentFullBody);
	}
	else
	{
		Play(GetMesh(), Anim);
	}
	if (bFirstPersonActive)
	{
		// Os bracos de 1a pessoa usam a versao propria (mesmos quadros-chave), se existir.
		Play(FirstPersonMesh, FPAnim ? FPAnim : Anim);
		FPSegEnd = End;
		bFPSegLoop = bLoop;
	}
}

bool AEAWCharacter::ChooseMusketParry(UAnimSequence*& OutAnim, UAnimSequence*& OutFP, bool bOnlyIfAttacking) const
{
	// Defesa como no video x1, conforme o golpe do inimigo mais perto: golpe de cima/salto -> mosquete na horizontal sobre a
	// cabeca; corte vindo da esquerda -> mosquete em pe a esquerda; da direita, estocadas, especial e golpe correndo -> a direita.
	// Sem golpe vindo: defesa alta (ou, com bOnlyIfAttacking, nao muda nada).
	EAttackDirection Incoming = EAttackDirection::Overhead;
	bool bAttacking = false;
	float Best = 400.f;
	for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
	{
		const float Dist = It->GetDistanceTo(this);
		if (*It != this && Dist < Best && It->GetCombat())
		{
			Best = Dist;
			const EMeleeState S = It->GetCombat()->GetState();
			bAttacking = S == EMeleeState::Windup || S == EMeleeState::Release;
			Incoming = bAttacking ? It->GetCombat()->GetDirection() : EAttackDirection::Overhead;
			if (It->CurrentWeapon == EEAWWeapon::Mosquete && (Incoming == EAttackDirection::SlashLeft || Incoming == EAttackDirection::SlashRight))
			{
				Incoming = EAttackDirection::Stab;   // no mosquete o botao esquerdo e a estocada
			}
		}
	}
	if (bOnlyIfAttacking && (!bAttacking || Incoming == EAttackDirection::Kick))
	{
		return false;
	}
	switch (Incoming)
	{
	case EAttackDirection::SlashLeft:  OutAnim = AnimMAparoEsq; OutFP = AnimMAparoEsqFP; break;
	case EAttackDirection::SlashRight: case EAttackDirection::Stab: case EAttackDirection::Special: case EAttackDirection::Sprint:
		OutAnim = AnimMAparoDir; OutFP = AnimMAparoDirFP; break;
	default: OutAnim = AnimMAparoAlto ? AnimMAparoAlto : AnimMAparoDir; OutFP = AnimMAparoAltoFP ? AnimMAparoAltoFP : AnimMAparoDirFP; break;
	}
	return true;
}

const TCHAR* AEAWCharacter::LadoNome(uint8 Lado)
{
	static const TCHAR* N[] = { TEXT("Frente"), TEXT("Tras"), TEXT("Esq"), TEXT("Dir") };
	return N[Lado & 3];
}

FString AEAWCharacter::FamilyPrefix() const
{
	switch (CurrentWeapon)
	{
	case EEAWWeapon::Faca:      return TEXT("AS_Faca_");
	case EEAWWeapon::Machado:   return TEXT("AS_Machado_");
	case EEAWWeapon::Mosquete:  return TEXT("AS_Mosquete_");
	case EEAWWeapon::Desarmado: return TEXT("AS_Desarmado_");
	case EEAWWeapon::Pistola:   return TEXT("AS_Pistola_");   // antes caia no sabre (a troca tocaria o guardar do sabre)
	default:                    return TEXT("AS_Sabre_");
	}
}

UAnimSequence* AEAWCharacter::CombatAnim(const FString& Name, bool bFP)
{
	// Animacoes de combate de todas as familias (Modelos/animacoes/combate_completo.py -> /Game/Personagem/Combate).
	const FString Key = bFP ? Name + TEXT("_FP") : Name;
	if (UAnimSequence** Found = CombatAnimCache.Find(Key))
	{
		return *Found;
	}
	UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Personagem/Combate/%s.%s"), *Key, *Key), nullptr, LOAD_NoWarn | LOAD_Quiet);
	CombatAnimCache.Add(Key, A);
	return A;
}

void AEAWCharacter::ChooseAttackAnim(EAttackDirection Direction, uint8 Step, UAnimSequence*& Out, UAnimSequence*& OutFP, FString& OutId,
	int32& WindupEnd, int32& ReleaseEnd, int32& Last)
{
	// Marcas (quadros a 30 fps) iguais em todas as familias: corte 15/24/41, de cima 17/27/45, estocada/soco 13/20/35,
	// correndo 10/18/36, chute/empurrao 8/13/30. OutId = nome do golpe nas pontes de combo (vazio = sem ponte).
	const FString P = FamilyPrefix();
	auto New = [&](const TCHAR* Name, const TCHAR* Id, int32 W, int32 R, int32 L)
	{
		Out = CombatAnim(P + Name, false); OutFP = CombatAnim(P + Name, true); OutId = Id; WindupEnd = W; ReleaseEnd = R; Last = L;
	};
	// Sabre: 3a pessoa nova (sintetizador, /Game/Personagem/Combate) quando existe; a 1a pessoa continua a antiga
	// (a referencia de 1 mao e so de 3a pessoa e a 1a pessoa feita dela ficava fora da tela).
	auto SabreNew = [&](UAnimSequence* A, UAnimSequence* AFP, const TCHAR* Name, const TCHAR* Id, int32 W, int32 R, int32 L)
	{
		UAnimSequence* N = CombatAnim(P + Name, false);
		UAnimSequence* NFP = CombatAnim(P + Name, true);   // 1a pessoa nova (camera na cabeca), quando importada
		Out = N ? N : A; OutFP = NFP ? NFP : AFP; OutId = Id; WindupEnd = W; ReleaseEnd = R; Last = L;
	};
	auto Old = [&](UAnimSequence* A, UAnimSequence* AFP, const TCHAR* Id, int32 W, int32 R, int32 L)
	{
		Out = A; OutFP = AFP; OutId = Id; WindupEnd = W; ReleaseEnd = R; Last = L;
	};
	const bool bOdd = Step % 2 == 1;   // golpes pares/impares da sequencia: alterna o lado (como na referencia)
	Out = nullptr; OutFP = nullptr;
	switch (CurrentWeapon)
	{
	case EEAWWeapon::Mosquete:
		// Botao esquerdo alterna estocada da cintura e estocada alta; E = estocada longa (no 2o golpe: pancada de cima); C = coronhada.
		switch (Direction)
		{
		// Item 4 (2026-11-30): golpes da baioneta pela lanca da referencia quando importados; senao os antigos.
		case EAttackDirection::SlashLeft:
			if (CombatAnim(P + TEXT("Estocada"), false)) New(TEXT("Estocada"), TEXT("Estocada"), 13, 20, 35);
			else Old(AnimMEstocada, AnimMEstocadaFP, TEXT("Estocada"), 13, 20, 35);
			break;
		case EAttackDirection::SlashRight: New(TEXT("Estocada_Alta"), TEXT("EstocadaAlta"), 13, 20, 35); break;
		case EAttackDirection::Overhead:
			if (bOdd) New(TEXT("DeCima"), TEXT("DeCima"), 17, 27, 45);
			else if (CombatAnim(P + TEXT("EstocadaLonga"), false)) New(TEXT("EstocadaLonga"), TEXT("EstocadaLonga"), 17, 27, 45);
			else Old(AnimMEstocadaLonga, AnimMEstocadaLongaFP, TEXT("EstocadaLonga"), 17, 27, 45);
			break;
		case EAttackDirection::Stab:
			if (CombatAnim(P + TEXT("Coronhada"), false)) New(TEXT("Coronhada"), TEXT("Coronhada"), 15, 24, 41);
			else Old(AnimMCoronhada, AnimMCoronhadaFP, TEXT("Coronhada"), 15, 24, 41);
			break;
		case EAttackDirection::Special: Old(AnimMEspecial, AnimMEspecialFP, TEXT(""), 14, 26, 50); break;
		case EAttackDirection::Sprint:  New(TEXT("Correndo"), TEXT(""), 10, 18, 36); break;
		case EAttackDirection::Jump:    Old(AnimMEstocadaLonga, AnimMEstocadaLongaFP, TEXT(""), 17, 27, 45); break;
		case EAttackDirection::Kick:    Old(AnimMChute, AnimMChuteFP, TEXT(""), 8, 13, 30); break;
		default: break;
		}
		if (!Out) Old(AnimMEstocada, AnimMEstocadaFP, TEXT(""), 13, 20, 35);
		return;
	case EEAWWeapon::Desarmado:
		// Botao esquerdo alterna jab e direto (o 1-2 do boxe); E = soco de cima; C = gancho (no 2o golpe, do outro lado).
		switch (Direction)
		{
		case EAttackDirection::SlashLeft:  New(TEXT("Soco_Esq"), TEXT("SocoEsq"), 13, 20, 35); break;
		case EAttackDirection::SlashRight: New(TEXT("Soco_Dir"), TEXT("SocoDir"), 13, 20, 35); break;
		case EAttackDirection::Overhead:
			if (Step >= 1 && LastAttackId == TEXT("DeCima")) New(TEXT("DeCima_Esq"), TEXT("DeCimaEsq"), 17, 27, 45); else New(TEXT("DeCima"), TEXT("DeCima"), 17, 27, 45);
			break;
		case EAttackDirection::Stab:
			if (bOdd) New(TEXT("Gancho_Esq"), TEXT("GanchoEsq"), 15, 24, 41); else New(TEXT("Gancho_Dir"), TEXT("GanchoDir"), 15, 24, 41);
			break;
		case EAttackDirection::Sprint: New(TEXT("Correndo"), TEXT(""), 10, 18, 36); break;
		case EAttackDirection::Jump:
			if (CombatAnim(P + TEXT("Salto"), false)) New(TEXT("Salto"), TEXT(""), 12, 19, 40); else New(TEXT("DeCima"), TEXT(""), 17, 27, 45);
			break;
		case EAttackDirection::Kick:
			// Chute da referencia (empurrao com o pe direito, joelho para em ~158 graus) quando importado; senao o empurrao antigo.
			if (CombatAnim(P + TEXT("Chute"), false)) New(TEXT("Chute"), TEXT(""), 5, 12, 26); else New(TEXT("Empurrao"), TEXT(""), 8, 13, 30);
			break;
		default:                       New(TEXT("Soco_Dir"), TEXT(""), 13, 20, 35); break;
		}
		break;
	default:
	{
		// Uma mao (sabre, faca, machado). O sabre usa as animacoes antigas onde elas existem.
		const bool bSabre = CurrentWeapon == EEAWWeapon::Sabre;
		switch (Direction)
		{
		case EAttackDirection::SlashLeft:
			if (bSabre) SabreNew(AnimCorteEsq, AnimCorteEsqFP, TEXT("Corte_Esq"), TEXT("CorteEsq"), 15, 24, 41); else New(TEXT("Corte_Esq"), TEXT("CorteEsq"), 15, 24, 41);
			break;
		case EAttackDirection::SlashRight:
			// sabre: reves antigo (o novo ainda e curto: 1,12 m x 1,44 m do antigo)
			if (bSabre)
			{
				UAnimSequence* NFP = CombatAnim(P + TEXT("Corte_Dir"), true);   // 1a pessoa nova; a 3a pessoa e a antiga (alcance)
				Old(AnimCorteDir, NFP ? NFP : AnimCorteDirFP, TEXT("CorteDir"), 15, 24, 41);
			}
			else New(TEXT("Corte_Dir"), TEXT("CorteDir"), 15, 24, 41);
			break;
		case EAttackDirection::Overhead:
			// o golpe de cima do outro lado so vem quando o golpe de cima se repete (na referencia: slash02 -> slash021)
			if (Step >= 1 && LastAttackId == TEXT("DeCima")) New(TEXT("DeCima_Esq"), TEXT("DeCimaEsq"), 17, 27, 45);
			else if (bSabre) SabreNew(AnimDeCima, AnimDeCimaFP, TEXT("DeCima"), TEXT("DeCima"), 17, 27, 45);
			else New(TEXT("DeCima"), TEXT("DeCima"), 17, 27, 45);
			break;
		case EAttackDirection::Stab:
			if (bSabre) SabreNew(AnimEstocada, nullptr, TEXT("Estocada"), TEXT("Estocada"), 13, 20, 35); else New(TEXT("Estocada"), TEXT("Estocada"), 13, 20, 35);
			break;
		case EAttackDirection::Special: Old(AnimSabreEspecial, AnimSabreEspecialFP, TEXT(""), 12, 22, 42); break;   // nao muda (bug #70)
		case EAttackDirection::Sprint:
			// 2026-11-30: correndo pela referencia (corrida armada -> golpe de cima) em todas, inclusive o sabre (3a e 1a pessoa na camera da cabeca)
			if (!CombatAnim(FamilyPrefix() + TEXT("Correndo"), false)) Old(AnimSabreCorrendo, AnimSabreCorrendoFP, TEXT(""), 10, 18, 36);
			else New(TEXT("Correndo"), TEXT(""), 10, 18, 36);
			break;
		case EAttackDirection::Jump:
			// 2026-11-30: golpe de cima com as pernas do pulo da referencia (joelhos ~50 graus no ar, pouso amortecido)
			if (CombatAnim(FamilyPrefix() + TEXT("Salto"), false)) New(TEXT("Salto"), TEXT(""), 12, 19, 40);
			else Old(AnimSabreSalto, AnimSabreSaltoFP, TEXT(""), 12, 19, 40);
			break;
		case EAttackDirection::Kick:
			// Chute da referencia (2026-11-30): empurrao com o pe ESQUERDO, recolhe 0,13 s, estica 0,13 s (joelho ~158 graus,
			// nao trava), volta 0,47 s. O antigo (feito a mao) nao esticava a perna (joelho 145 graus no impacto).
			if (CombatAnim(P + TEXT("Chute"), false)) New(TEXT("Chute"), TEXT(""), 5, 9, 23); else Old(AnimChute, nullptr, TEXT(""), 8, 13, 30);
			break;
		default: break;
		}
		break;
	}
	}
	if (!Out)
	{
		// Falta a animacao nova (ainda nao importada): usa o corte do sabre.
		Old(AnimCorteEsq, AnimCorteEsqFP, TEXT(""), 15, 24, 41);
	}
}

void AEAWCharacter::PlayReactionThenBase(UAnimSequence* A, UAnimSequence* AFP, float Duration)
{
	// Reacao inteira (impacto na guarda, desvio) e depois a pose base do estado atual (guarda ou defesa segurada).
	const EMeleeState State = Combat->GetState();
	const EAttackDirection Dir = Combat->GetDirection();
	if (!A)
	{
		bReactionDone = true;
		HandleCombatState(State, Dir);
		return;
	}
	PlaySegment(A, 0.f, A->SequenceLength, Duration, false, AFP);
	TWeakObjectPtr<AEAWCharacter> Self(this);
	const uint8 Serial = Combat->GetSerial();
	GetWorldTimerManager().SetTimer(ReactionTimer, FTimerDelegate::CreateLambda([Self, Serial, State, Dir]()
	{
		if (Self.IsValid() && Self->Combat->GetSerial() == Serial)
		{
			Self->bReactionDone = true;
			Self->HandleCombatState(State, Dir);
		}
	}), FMath::Max(0.05f, Duration), false);
}

void AEAWCharacter::HandleCombatState(EMeleeState NewState, EAttackDirection Direction)
{
	if (NewState != EMeleeState::Release)
	{
		SpecialGuideTime = 0.f;   // golpe interrompido (aparado, atordoado, ferido): para de conduzir o especial da faca
	}
	if (!bAnimated)
	{
		return;
	}
	const bool bMusket = CurrentWeapon == EEAWWeapon::Mosquete;
	if (NewState != EMeleeState::Incapacitated && bMusket && !bBayonet)
	{
		return;   // mosquete em modo de tiro: quem anima e o HandleFirearmState
	}
	// Marcas de tempo das animacoes (30 fps): quadro f -> (f-1)/30 s. As do mosquete usam as mesmas marcas.
	auto T = [](int32 Frame) { return (Frame - 1) / 30.f; };
	const float D = Combat->GetStateDuration();
	const bool bFists = CurrentWeapon == EEAWWeapon::Desarmado;
	const bool bSabre = CurrentWeapon == EEAWWeapon::Sabre;
	const FString P = FamilyPrefix();
	// Reacao (impacto na guarda, desvio...) ja tocada: agora so a pose base do estado.
	const EMeleeReaction Reaction = bReactionDone ? EMeleeReaction::None : Combat->GetReaction();
	const uint8 RDir = Combat->GetReactDir();
	const EMeleeState PrevState = bReactionDone ? NewState : LastAnimState;
	bReactionDone = false;
	LastAnimState = NewState;
	GetWorldTimerManager().ClearTimer(ReactionTimer);

	UAnimSequence* Attack = nullptr;
	UAnimSequence* AttackFP = nullptr;
	FString AttackId;
	int32 WindupEnd = 15, ReleaseEnd = 24, Last = 41;
	ChooseAttackAnim(Direction, Combat->GetComboStep(), Attack, AttackFP, AttackId, WindupEnd, ReleaseEnd, Last);

	// Chute/empurrao, golpe de salto e esquiva: as pernas seguem a animacao (nos outros estados, as pernas voltam ao movimento).
	const bool bAttackState = NewState == EMeleeState::Windup || NewState == EMeleeState::Release || NewState == EMeleeState::Recovery;
	bSegmentFullBody = (bAttackState && (Direction == EAttackDirection::Kick || (Direction == EAttackDirection::Jump && !bMusket)))
		|| NewState == EMeleeState::Dodge;
	// O que acerta: no chute e a perna (do joelho a ponta do pe); no desarmado, o antebraco e o punho do braco que golpeia.
	if (NewState == EMeleeState::Windup)
	{
		if (bFists)
		{
			const bool bLeft = AttackId == TEXT("SocoEsq") || AttackId == TEXT("GanchoEsq") || AttackId == TEXT("DeCimaEsq");
			Combat->GripSocket = bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r");
			Combat->TipSocket = bLeft ? TEXT("hand_l") : TEXT("hand_r");
			Combat->AnimBladeStart = 16.f; Combat->AnimBladeLength = 20.f;
		}
		else if (Direction == EAttackDirection::Kick)
		{
			// Perna que acerta: o chute novo de sabre/faca/machado e com a esquerda (como a referencia); punhos e mosquete, a direita.
			const bool bLeftKick = !bMusket && !bFists && CombatAnim(FamilyPrefix() + TEXT("Chute"), false) != nullptr;
			Combat->GripSocket = bLeftKick ? TEXT("calf_l") : TEXT("calf_r"); Combat->TipSocket = bLeftKick ? TEXT("ball_l") : TEXT("ball_r");
			Combat->AnimBladeStart = 12.f; Combat->AnimBladeLength = 0.f;
		}
		else if (!SavedGrip.IsNone())
		{
			Combat->GripSocket = SavedGrip; Combat->TipSocket = SavedTip;
			Combat->AnimBladeStart = SavedBladeStart; Combat->AnimBladeLength = SavedBladeLength;
		}
	}
	if (bMusket && NewState == EMeleeState::Windup && Direction != EAttackDirection::Kick)
	{
		// O que corta: coronhada = coronha (do punho ate a soleira); estocadas e pancada = baioneta (da boca a ponta).
		const bool bButt = Direction == EAttackDirection::Stab;
		Combat->GripSocket = bButt ? TEXT("arma") : TEXT("arma_boca");
		Combat->TipSocket = bButt ? TEXT("arma_coronha") : TEXT("arma_ponta");
	}

	// Guarda, defesa, finta e golpe aparado da familia (o sabre e o mosquete usam as que ja tinham).
	auto Fam = [&](const TCHAR* Name, UAnimSequence*& FP) -> UAnimSequence*
	{
		FP = CombatAnim(P + Name, true);
		return CombatAnim(P + Name, false);
	};
	UAnimSequence* Guard = nullptr; UAnimSequence* GuardFP = nullptr;
	UAnimSequence* Parry = nullptr; UAnimSequence* ParryFP = nullptr;
	UAnimSequence* Feint = nullptr; UAnimSequence* FeintFP = nullptr;
	UAnimSequence* Blocked = nullptr; UAnimSequence* BlockedFP = nullptr;
	if (bMusket)
	{
		Guard = AnimMGuardaBaioneta ? AnimMGuardaBaioneta : AnimMGuarda;
		GuardFP = AnimMGuardaBaionetaFP ? AnimMGuardaBaionetaFP : AnimMGuardaFP;
		Parry = AnimParry; ParryFP = AnimParryFP;
		ChooseMusketParry(Parry, ParryFP, false);
		Feint = AnimMFinta; FeintFP = AnimMFintaFP;
		Blocked = AnimMBloqueado; BlockedFP = AnimMBloqueadoFP;
		// bloqueado pela lanca da referencia (item 4, 2026-11-30) quando importado
		if (UAnimSequence* B = CombatAnim(FamilyPrefix() + TEXT("Bloqueado"), false)) { Blocked = B; BlockedFP = CombatAnim(FamilyPrefix() + TEXT("Bloqueado"), true); }
	}
	else if (bSabre)
	{
		// 3a pessoa nova quando existe (sintetizador), 1a pessoa antiga (ver ChooseAttackAnim)
		auto N = [&](const TCHAR* Name, UAnimSequence* A) { UAnimSequence* X = CombatAnim(FamilyPrefix() + Name, false); return X ? X : A; };
		auto NFP = [&](const TCHAR* Name, UAnimSequence* A) { UAnimSequence* X = CombatAnim(FamilyPrefix() + Name, true); return X ? X : A; };
		Guard = N(TEXT("Guarda"), AnimGuarda); GuardFP = NFP(TEXT("Guarda"), nullptr);
		Parry = N(TEXT("Parry"), AnimParry); ParryFP = NFP(TEXT("Parry"), AnimParryFP);
		Feint = N(TEXT("Finta"), AnimFinta); FeintFP = NFP(TEXT("Finta"), AnimFintaFP);
		Blocked = N(TEXT("Bloqueado"), AnimBloqueado); BlockedFP = NFP(TEXT("Bloqueado"), AnimBloqueadoFP);
	}
	else
	{
		Guard = Fam(TEXT("Guarda"), GuardFP); Parry = Fam(TEXT("Parry"), ParryFP);
		Feint = Fam(TEXT("Finta"), FeintFP); Blocked = Fam(TEXT("Bloqueado"), BlockedFP);
	}
	if (!Guard) { Guard = AnimGuarda; GuardFP = nullptr; }
	if (!Parry) { Parry = AnimParry; ParryFP = AnimParryFP; }
	if (!Feint) { Feint = AnimFinta; FeintFP = AnimFintaFP; }
	if (!Blocked) { Blocked = AnimBloqueado; BlockedFP = AnimBloqueadoFP; }
	if (!Attack || !Guard)
	{
		return;
	}
	// Impacto na guarda: no mosquete, o lado vem da defesa escolhida (alta, esquerda ou direita).
	auto ImpactAnim = [&](UAnimSequence*& FP) -> UAnimSequence*
	{
		static const TCHAR* Imp[] = { TEXT("Defesa_Alta"), TEXT("Defesa_Esq"), TEXT("Defesa_Dir"), TEXT("Defesa_Estocada") };
		uint8 I = RDir & 3;
		if (bMusket && LastParryAnim)
		{
			I = LastParryAnim == AnimMAparoAlto ? 0 : LastParryAnim == AnimMAparoEsq ? 1 : 2;
		}
		return Fam(Imp[I], FP);
	};

	switch (NewState)
	{
	case EMeleeState::Idle:
		LastAttackId.Empty();
		PendingAttackId.Empty();
		if (Reaction == EMeleeReaction::Deflect || Reaction == EMeleeReaction::BlockImpact)
		{
			// Parry bem-sucedido: desvio (no tempo certo) ou impacto na guarda, e depois a guarda.
			UAnimSequence* RFP = nullptr;
			UAnimSequence* R = Reaction == EMeleeReaction::Deflect ? Fam(TEXT("Desvio"), RFP) : ImpactAnim(RFP);
			PlayReactionThenBase(R, RFP, R ? R->SequenceLength : 0.f);
			break;
		}
		if (bRunPose)
		{
			UAnimSequence* RunFP = nullptr;
			if (UAnimSequence* Run = Fam(TEXT("Correr"), RunFP))
			{
				PlaySegment(Run, 0.f, Run->SequenceLength, Run->SequenceLength, true, RunFP);   // correndo: pose de corrida da referencia
				break;
			}
		}
		PlaySegment(Guard, 0.f, Guard->SequenceLength, Guard->SequenceLength, true, GuardFP);
		break;
	case EMeleeState::Windup:
	{
		PendingAttackId = AttackId;
		// Combo: ponte do fim do golpe anterior direto para a preparacao deste (sem passar pela guarda).
		if (Combat->GetComboStep() >= 1 && (PrevState == EMeleeState::Release || PrevState == EMeleeState::Recovery)
			&& !LastAttackId.IsEmpty() && !AttackId.IsEmpty() && LastAttackId != AttackId)
		{
			UAnimSequence* BFP = nullptr;
			if (UAnimSequence* Bridge = Fam(*FString::Printf(TEXT("Combo_%s_%s"), *LastAttackId, *AttackId), BFP))
			{
				PlaySegment(Bridge, 0.f, Bridge->SequenceLength, D, false, BFP);
				break;
			}
		}
		// A carga do especial dura ate soltar: o braco vai para tras em ~0,55 s e fica la.
		PlaySegment(Attack, T(1), T(WindupEnd), Direction == EAttackDirection::Special ? 0.55f : D, false, AttackFP);
		break;
	}
	case EMeleeState::Release:
		LastAttackId = AttackId;
		PlaySegment(Attack, T(WindupEnd), T(ReleaseEnd), D, false, AttackFP);
		// O corpo avanca com o golpe (maior na estocada).
		if ((HasAuthority() || IsLocallyControlled()) && Direction != EAttackDirection::Sprint)   // correndo: o corpo ja vai
		{
			float Lunge = Direction == EAttackDirection::Stab ? LungeStab : Direction == EAttackDirection::Kick ? 560.f : LungeSlash;   // chute: passo para a frente (alcance ~1,5 m, a distancia normal de luta)
			FVector LungeDir = GetActorForwardVector();
			if (Direction == EAttackDirection::Special)
			{
				// Investida do especial: mira o inimigo a frente (ate 4 m, 40 graus) e para na distancia de acerto da arma,
				// em vez de atropelar quem esta perto (faca) ou parar curto (baioneta).
				Lunge = LungeSpecial;
				const float StopDist = CurrentWeapon == EEAWWeapon::Faca ? 85.f : CurrentWeapon == EEAWWeapon::Machado ? 130.f
					: CurrentWeapon == EEAWWeapon::Mosquete ? 175.f : 140.f;
				AEAWCharacter* Target = nullptr;
				float Best = 400.f;
				for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
				{
					const FVector To = (It->GetActorLocation() - GetActorLocation());
					const float Dist = To.Size2D();
					if (*It != this && It->Wounds->CanFight() && Dist < Best
						&& FVector::DotProduct(To.GetSafeNormal2D(), GetActorForwardVector()) > FMath::Cos(FMath::DegreesToRadians(40.f)))
					{
						Best = Dist;
						Target = *It;
					}
				}
				if (Target)
				{
					LungeDir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
					SetActorRotation(FRotator(0.f, LungeDir.Rotation().Yaw, 0.f));
					if (CurrentWeapon == EEAWWeapon::Faca)
					{
						// A estocada do especial sai ~30 cm a direita da linha do corpo; a lamina curta da faca passava ao lado.
						// Continua de frente para o alvo, mas anda para um ponto 30 cm a esquerda dele (o alvo fica na frente da mao).
						const FVector Right = FRotationMatrix(FRotator(0.f, LungeDir.Rotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y);
						LungeDir = (Target->GetActorLocation() - Right * 30.f - GetActorLocation()).GetSafeNormal2D();
					}
					// Distancia percorrida ~ v^2 / (2 * 5800 cm/s^2) (medido no teste com o sabre).
					const float Need = FMath::Max(0.f, Best - StopDist);
					Lunge = FMath::Clamp(FMath::Sqrt(2.f * 5800.f * Need), 200.f, 1100.f);
					if (CurrentWeapon == EEAWWeapon::Faca)
					{
						SpecialGuideTarget = Target;   // a investida vira so o empurrao inicial; quem acerta a distancia e a conducao
						SpecialGuideTime = 0.25f;
					}
				}
			}
			// (sem golpe final com passo maior: a sequencia e como a da referencia)
			LaunchCharacter(LungeDir * Lunge, false, false);
			UE_LOG(LogEAWCombat, Verbose, TEXT("%s investida: %.0f cm/s (dir %d)"), *GetName(), Lunge, (int32)Direction);
		}
		break;
	case EMeleeState::Recovery:
		PlaySegment(Attack, T(ReleaseEnd), T(Last), D, false, AttackFP);
		if (HasAuthority())
		{
			for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
			{
				if (*It != this) UE_LOG(LogEAWCombat, Verbose, TEXT("%s fim do golpe: %.0f cm do %s"), *GetName(), It->GetDistanceTo(this), *It->GetName());
			}
		}
		break;
	case EMeleeState::Parry:
	{
		LastParryAnim = Parry; LastParryAnimFP = ParryFP;
		// Cancelou o golpe na preparacao para defender: ponte da preparacao direto para a guarda alta.
		UAnimSequence* CFP = nullptr;
		UAnimSequence* Cancel = PrevState == EMeleeState::Windup && !PendingAttackId.IsEmpty()
			? Fam(*FString::Printf(TEXT("%s_ParaDefesa"), *PendingAttackId), CFP) : nullptr;
		PendingAttackId.Empty();
		if (Cancel && !bMusket)
		{
			PlaySegment(Cancel, 0.f, Cancel->SequenceLength, FMath::Min(D, Cancel->SequenceLength), false, CFP);
		}
		else
		{
			PlaySegment(Parry, T(1), T(10), D, false, ParryFP);
		}
		break;
	}
	case EMeleeState::Block:
		// Defesa segurada: fica na pose da defesa (quadro 10) enquanto segura; as pernas andam por baixo.
		if (LastParryAnim) { Parry = LastParryAnim; ParryFP = LastParryAnimFP; }
		if (Reaction == EMeleeReaction::BlockImpact)
		{
			UAnimSequence* RFP = nullptr;
			UAnimSequence* R = ImpactAnim(RFP);
			PlayReactionThenBase(R, RFP, R ? R->SequenceLength : 0.f);
			break;
		}
		{
			// Defesa segurada viva: a pose da defesa com o balanco do idle da referencia, em laco (antes: congelada num quadro).
			UAnimSequence* HoldFP = nullptr;
			UAnimSequence* Hold = bMusket ? nullptr : Fam(TEXT("Defesa_Segura"), HoldFP);
			if (Hold && (HoldFP || !bFirstPersonActive))
			{
				PlaySegment(Hold, 0.f, Hold->SequenceLength, Hold->SequenceLength, true, HoldFP);
			}
			else
			{
				PlaySegment(Parry, T(9), T(10), 0.1f, false, ParryFP);
			}
		}
		break;
	case EMeleeState::ParryRecovery:
		if (LastParryAnim) { Parry = LastParryAnim; ParryFP = LastParryAnimFP; }
		PlaySegment(Parry, T(10), T(20), D, false, ParryFP);
		break;
	case EMeleeState::Feint:
		PlaySegment(Feint, T(11), T(19), D, false, FeintFP);
		break;
	case EMeleeState::Stunned:
	{
		// Atordoado depois do chute (4 lados), reacao ao golpe (4 lados), guarda quebrada, ou golpe aparado.
		UAnimSequence* RFP = nullptr;
		UAnimSequence* R = nullptr;
		if (Reaction == EMeleeReaction::Kicked) R = Fam(*FString::Printf(TEXT("Atordoado_%s"), LadoNome(RDir)), RFP);
		else if (Reaction == EMeleeReaction::Hit) R = Fam(*FString::Printf(TEXT("Reacao_%s"), LadoNome(RDir)), RFP);
		else if (Reaction == EMeleeReaction::GuardBroken) R = Fam(TEXT("Defesa_Quebrada"), RFP);
		if (R)
		{
			PlaySegment(R, 0.f, R->SequenceLength, D, false, RFP);
		}
		else
		{
			PlaySegment(Blocked, T(1), T(17), D, false, BlockedFP);
		}
		break;
	}
	case EMeleeState::Dodge:
	{
		UAnimSequence* RFP = nullptr;
		UAnimSequence* R = Fam(*FString::Printf(TEXT("Esquiva_%s"), LadoNome(RDir)), RFP);
		if (R)
		{
			PlaySegment(R, 0.f, R->SequenceLength, D, false, RFP);
		}
		// O passo (a animacao nao anda): frente, tras, esquerda ou direita.
		if (HasAuthority() || IsLocallyControlled())
		{
			const FVector F = GetActorForwardVector(), Rt = GetActorRightVector();
			const FVector Dir = RDir == 0 ? F : RDir == 1 ? -F : RDir == 2 ? -Rt : Rt;
			LaunchCharacter(Dir * 680.f, true, false);
		}
		break;
	}
	case EMeleeState::Incapacitated: StartRagdoll(); break;
	default: break;
	}
}

void AEAWCharacter::BeginDeathCommon()
{
	if (bDeathBegun)
	{
		return;
	}
	bDeathBegun = true;
	DeathBeginTime = GetWorld()->GetTimeSeconds();
	// Ao cair, o dono passa a ver o proprio corpo (os bracos de 1a pessoa somem).
	if (bFirstPersonActive)
	{
		FirstPersonMesh->SetVisibility(false);
		WeaponFP->SetVisibility(false);
		GetMesh()->SetOwnerNoSee(false);
		WeaponTP->SetOwnerNoSee(false);
		Camera->SetRelativeLocation(FVector::ZeroVector);
		Camera->SetFieldOfView(FPFieldOfView);
	}
	// O morto larga a arma da mao: ela cai com fisica e pode ser pega por outro soldado (F).
	if (HasAuthority())
	{
		DropWeapon(CurrentWeapon, !IsFirearmWeapon(CurrentWeapon) || Firearm->IsLoaded(), LastHitDir * 150.f);
	}
	WeaponTP->SetVisibility(false);
	// A capsula nao pode segurar o corpo caido; as hitboxes de pe nao podem receber golpes no ar.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (UCapsuleComponent* Hitbox : Hitboxes)
	{
		Hitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hitbox->SetHiddenInGame(true);
	}
}

void AEAWCharacter::MarkDeathAnim(uint8 Kind)
{
	UAnimSequence* Anim = DeathAnimFor(Kind);
	if (HasAuthority() && bAnimated && Anim && !GetMesh()->IsSimulatingPhysics() && Wounds->CanFight())
	{
		DeathAnimKind = Kind;
	}
}

UAnimSequence* AEAWCharacter::DeathAnimFor(uint8 Kind) const
{
	switch (Kind)
	{
	case Death_Pescoco: return AnimMortePescoco;
	case Death_Especial: return AnimMorteEspecial;
	case Death_Frente: return AnimMorteFrente;
	case Death_Costas: return AnimMorteCostas;
	case Death_Esq: return AnimMorteEsq;
	case Death_Dir: return AnimMorteDireita;
	case Death_Agachado: return AnimMorteAgachado;
	case Death_AgachadoFrente: return AnimMorteAgachadoFrente;
	case Death_Agonia: return AnimAgoniaQueda;
	default: return nullptr;
	}
}

uint8 AEAWCharacter::DeathKindForHit(const FVector& PushDir) const
{
	// Para onde o golpe empurra, no referencial do soldado (as animacoes caem para esse lado):
	// empurrado para frente (golpe pelas costas) -> cai de frente; para tras (golpe de frente) -> cai de costas; lados idem.
	const FVector D = PushDir.GetSafeNormal2D();
	const float F = FVector::DotProduct(D, GetActorForwardVector());
	const float R = FVector::DotProduct(D, GetActorRightVector());
	if (bIsCrouched)
	{
		return F > 0.f ? Death_AgachadoFrente : Death_Agachado;   // agachado: cai para frente ou para tras
	}
	if (FMath::Abs(F) >= FMath::Abs(R))
	{
		return F > 0.f ? Death_Frente : Death_Costas;
	}
	return R > 0.f ? Death_Dir : Death_Esq;
}

void AEAWCharacter::ClearDeathAnimMark()
{
	if (HasAuthority() && !bAnimDying && Wounds->CanFight())
	{
		DeathAnimKind = 0;
	}
}

void AEAWCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	AEAWBloodFX::ClearStainsOf(this);   // o sangue deste soldado some quando ele sai do jogo / renasce
	Super::EndPlay(Reason);
}

uint8 AEAWCharacter::NacaoPorNome(const FString& Nome, uint8 Padrao)
{
	const FString N = Nome.ToUpper();
	if (N.StartsWith(TEXT("FR"))) return 0;
	if (N.StartsWith(TEXT("GB")) || N.StartsWith(TEXT("BR")) || N.StartsWith(TEXT("UK")) || N.StartsWith(TEXT("IN"))) return 1;
	return Padrao;
}

void AEAWCharacter::OnRep_Nacao()
{
	AplicarNacao();
}

void AEAWCharacter::AplicarNacao()
{
	const uint8 N = FMath::Min<uint8>(Nacao, 1);
	USkeletalMesh* Corpo = MeshNacao[N];
	if (!Corpo)
	{
		return;   // fardas ainda nao importadas: fica o manequim
	}
	if (GetMesh()->SkeletalMesh != Corpo)
	{
		GetMesh()->SetSkeletalMesh(Corpo, false);
		WeaponTP->SetMasterPoseComponent(GetMesh(), true);
	}
	if (FirstPersonMesh->SkeletalMesh != Corpo)
	{
		FirstPersonMesh->SetSkeletalMesh(Corpo, false);
		WeaponFP->SetMasterPoseComponent(FirstPersonMesh, true);
		if (bFirstPersonActive)
		{
			FirstPersonMesh->HideBoneByName(TEXT("neck_01"), EPhysBodyOp::PBO_None);
			FirstPersonMesh->HideBoneByName(TEXT("thigh_l"), EPhysBodyOp::PBO_None);
			FirstPersonMesh->HideBoneByName(TEXT("thigh_r"), EPhysBodyOp::PBO_None);
		}
	}
	USkeletalMesh** P = &PecasNacao[N * 7];
	if (P[0]) PecaCabeca = P[0];
	if (P[1]) PecaBracoE = P[1];
	if (P[2]) PecaBracoD = P[2];
	if (P[3]) PecaPernaE = P[3];
	if (P[4]) PecaPernaD = P[4];
	PecaCoxaE = P[5] ? P[5] : PecaPernaE;
	PecaCoxaD = P[6] ? P[6] : PecaPernaD;
}

void AEAWCharacter::OnRep_DeathAnim()
{
	if (DeathAnimKind != 0)
	{
		if (bAnimated && !bAnimDying && GetMesh()->IsSimulatingPhysics() && GetWorld()->GetTimeSeconds() - DeathBeginTime < 0.35f
			&& CutBone == NAME_None && HiddenBones.Num() == 0)
		{
			GetMesh()->SetSimulatePhysics(false);
			GetMesh()->SetAllBodiesPhysicsBlendWeight(0.f);
			GetMesh()->SetCollisionProfileName(TEXT("CharacterMesh"));
			GetMesh()->SetCollisionResponseToChannel(ECC_Melee, ECR_Ignore);
			GetMesh()->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
			GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -88.f), FRotator(0.f, -90.f, 0.f));
		}
		StartAnimDeath();
	}
	else
	{
		EndAnimDeath();
	}
}

void AEAWCharacter::StartAnimDeath()
{
	UAnimSequence* DeathAnim = DeathAnimFor(DeathAnimKind);
	if (bAnimDying || !bAnimated || !DeathAnim || GetMesh()->IsSimulatingPhysics())
	{
		return;
	}
	bAnimDying = true;
	bAgonyLoop = false;
	bLimp = false;
	AnimDeathStart = GetWorld()->GetTimeSeconds();
	BeginDeathCommon();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	CustomTimeDilation = 1.f;
	if (HitReactAlpha > 0.f)
	{
		GetMesh()->SetAllBodiesBelowSimulatePhysics(TEXT("spine_01"), false, true);
		HitReactAlpha = 0.f;
	}
	// Corpo inteiro na animacao da morte; a ultima pose fica.
	GetMesh()->PlayAnimation(DeathAnim, false);
	if (DeathAnimKind >= Death_Frente)
	{
		// Mortes do Mixamo: cai para o lado do empurrao (ou agoniza); o ferimento escorre e faz poca; o membro do golpe
		// (bala muito forte, corte que deixa em agonia) sai mesmo com o corpo animado.
		BleedFromWound();
		TryDismember();
		UE_LOG(LogEAWCombat, Log, TEXT("%s: morte animada %d (%s)"), *GetName(), (int32)DeathAnimKind, *DeathAnim->GetName());
		return;
	}
	if (DeathAnimKind == 2)
	{
		// Golpe especial: a ferida do peito sangra pelas duas aberturas (frente e costas) no ritmo do coracao,
		// pingando no chao enquanto ele cai; depois a poca cresce embaixo do tronco.
		if (AEAWBloodFX::IsGoreEnabled())
		{
			const FTransform Chest = GetMesh()->GetSocketTransform(TEXT("spine_03"));
			const FVector Fwd = GetActorForwardVector();
			AEAWBloodFX::Jet(GetWorld(), GetMesh(), TEXT("spine_03"), Chest.GetLocation() + Fwd * 14.f, (Fwd + FVector(0.f, 0.f, -0.3f)).GetSafeNormal(),
				9.f, 160.f, 140.f);
			AEAWBloodFX::Jet(GetWorld(), GetMesh(), TEXT("spine_03"), Chest.GetLocation() - Fwd * 14.f, (-Fwd + FVector(0.f, 0.f, -0.2f)).GetSafeNormal(),
				7.f, 110.f, 110.f);
			// A poca nasce quando o corpo termina de cair (a animacao dura 3,3 s).
			AEAWBloodFX::Pool(GetWorld(), GetMesh(), TEXT("spine_03"), 85.f, 16.f, 3.2f);
			AEAWBloodFX::Pool(GetWorld(), GetMesh(), TEXT("pelvis"), 50.f, 14.f, 3.6f);
		}
		UE_LOG(LogEAWCombat, Log, TEXT("%s: morto pelo golpe especial -> animacao de morte e poca de sangue"), *GetName());
		return;
	}
	// Arteria cortada: dois jatos (entrada e saida da bala) que pulsam com o coracao e enfraquecem em ~10 s.
	if (AEAWBloodFX::IsGoreEnabled())
	{
		AEAWBloodFX::Pool(GetWorld(), GetMesh(), TEXT("neck_01"), 70.f, 15.f, 5.0f);   // animacao de 5,8 s
		const FTransform Neck = GetMesh()->GetSocketTransform(TEXT("neck_01"));
		const FVector Side = GetActorRightVector();
		const FVector Fwd = GetActorForwardVector();
		const FVector P = Neck.GetLocation() + FVector(0.f, 0.f, 4.f);
		AEAWBloodFX::Jet(GetWorld(), GetMesh(), TEXT("neck_01"), P + Side * 5.f + Fwd * 2.f, (Side * 0.8f + Fwd * 0.4f + FVector(0.f, 0.f, 0.45f)).GetSafeNormal(),
			10.f, 420.f, 560.f);
		AEAWBloodFX::Jet(GetWorld(), GetMesh(), TEXT("neck_01"), P - Side * 5.f + Fwd * 1.f, (-Side * 0.8f + Fwd * 0.2f + FVector(0.f, 0.f, 0.3f)).GetSafeNormal(),
			7.f, 260.f, 420.f);
	}
	UE_LOG(LogEAWCombat, Log, TEXT("%s: tiro no pescoco -> animacao de morte e jato arterial"), *GetName());
}

void AEAWCharacter::EndAnimDeath()
{
	if (!bAnimDying)
	{
		return;
	}
	bAnimDying = false;
	bDeathBegun = false;
	bAgonyLoop = false;
	bLimp = false;
	AEAWBloodFX::ClearStainsOf(this);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UEAWAnimInstance::StaticClass());
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (bFirstPersonActive)
	{
		FirstPersonMesh->SetVisibility(true);
		GetMesh()->SetOwnerNoSee(true);
	}
	for (UCapsuleComponent* Hitbox : Hitboxes)
	{
		Hitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Hitbox->SetHiddenInGame(!bShowHitboxes);
	}
	AttachWeaponToSkeleton();
}

void AEAWCharacter::StartRagdoll()
{
	if (!bAnimated || GetMesh()->IsSimulatingPhysics())
	{
		return;
	}
	// Tiro no pescoco / golpe especial: a morte e a animacao, nao o ragdoll.
	if (DeathAnimKind != 0 || bAnimDying)
	{
		StartAnimDeath();
		return;
	}
	BeginDeathCommon();
	// Limpa a fisica parcial do tronco e a trava de tempo antes de virar ragdoll (senao o corpo "voa").
	CustomTimeDilation = 1.f;
	if (HitReactAlpha > 0.f)
	{
		GetMesh()->SetAllBodiesBelowSimulatePhysics(TEXT("spine_01"), false, true);
		HitReactAlpha = 0.f;
	}
	EnablePhysicsBody();
	// Empurrao do golpe: o tronco e jogado para tras e o corpo cai em vez de "murchar" devagar.
	// Cai na direcao do ultimo golpe recebido (se nao houver, para tras).
	const FVector FallDir = LastHitDir.IsNearlyZero() ? -GetActorForwardVector() : LastHitDir;
	HitReactAlpha = 0.f;
	GetMesh()->SetAllBodiesBelowPhysicsBlendWeight(TEXT("spine_01"), 1.f, false, true);
	GetMesh()->AddImpulseToAllBodiesBelow(FallDir * 280.f + FVector(0.f, 0.f, -60.f), TEXT("spine_01"), true, true);
	// Se o golpe que derrubou acabou de chegar, o membro atingido se solta agora; o ferimento escorre.
	TryDismember();
	BleedFromWound();
}

void AEAWCharacter::EnablePhysicsBody()
{
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	// Soldados vivos nao empurram o corpo caido (o CharacterMovement aplicava forca e o corpo "voava").
	GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
	GetMesh()->SetAllPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	// Amortecimento: corpo pesado, sem pernas e bracos balancando no ar depois de cair.
	for (FBodyInstance* Body : GetMesh()->Bodies)
	{
		if (Body)
		{
			Body->LinearDamping = 0.6f;
			Body->AngularDamping = 4.f;
			Body->UpdateDampingProperties();
		}
	}
	GetMesh()->WakeAllRigidBodies();
}

void AEAWCharacter::GoLimp()
{
	// Fim da agonia (golpe final ou 10 s): a animacao para e o corpo cai mole a partir da pose em que esta.
	if (!bAnimDying || bLimp || !bAnimated || GetMesh()->IsSimulatingPhysics())
	{
		return;
	}
	bLimp = true;
	GetMesh()->Stop();
	EnablePhysicsBody();
	GetMesh()->SetAllBodiesPhysicsBlendWeight(1.f);
	UE_LOG(LogEAWCombat, Log, TEXT("%s: fim da agonia -> corpo mole"), *GetName());
}

void AEAWCharacter::BleedFromWound()
{
	// Blood Impact Effect "Drip" (2026-11-30): na morte, o ferimento do golpe/bala que matou escorre ate o chao enquanto o
	// corpo cai e continua deitado; poca embaixo. Uma vez por morte; nao nas mortes de esfacelamento (ja tem o proprio sangue).
	if (bWoundBled || bGoreDeath || bLastHitBlunt || !bAnimated || !AEAWBloodFX::IsGoreEnabled() || GetNetMode() == NM_DedicatedServer
		|| DeathAnimKind == Death_Agonia || DeathAnimKind == Death_Pescoco || DeathAnimKind == Death_Especial
		|| GetWorld()->GetTimeSeconds() - LastHitTime > 0.5f || LastHitLocation.IsNearlyZero())
	{
		return;
	}
	const FName Bone = GetMesh()->FindClosestBone(LastHitLocation);
	if (Bone == NAME_None || HiddenBones.Contains(Bone))
	{
		return;
	}
	bWoundBled = true;
	const bool bTronco = LastHitRegion == EBodyRegion::Torso || LastHitRegion == EBodyRegion::None || LastHitRegion == EBodyRegion::Neck;
	const float Forca = bTronco ? 1.f : 0.6f;
	// o fio sai 4 cm para fora do ferimento (o ponto do acerto fica dentro do corpo fisico), senao cai por dentro da farda
	const FVector Fora = LastHitDir.IsNearlyZero() ? FVector::ZeroVector : -LastHitDir.GetSafeNormal() * 4.f;
	AEAWBloodFX::Drip(GetWorld(), GetMesh(), Bone, LastHitLocation + Fora, 14.f * Forca, 140.f * Forca, Forca);
	AEAWBloodFX::Pool(GetWorld(), GetMesh(), Bone, 55.f + 45.f * Forca, 12.f, 2.2f);
	UE_LOG(LogEAWCombat, Log, TEXT("%s: ferimento escorrendo (osso %s, forca %.1f)"), *GetName(), *Bone.ToString(), Forca);
}

void AEAWCharacter::NoteHit(EBodyRegion Region, const FVector& Location, const FVector& Dir, bool bAllowDismember, bool bAllowArm, bool bAllowLeg)
{
	LastHitRegion = Region;
	bDismemberAllowed = bAllowDismember;
	bArmCutAllowed = bAllowArm;
	bLegCutAllowed = bAllowLeg;
	// Teste: -EAWTesteCorte=Cabeca|Braco|Perna faz qualquer golpe contar como essa regiao no corte.
	FString Teste;
	if (FParse::Value(FCommandLine::Get(), TEXT("EAWTesteCorte="), Teste))
	{
		LastHitRegion = Teste == TEXT("Cabeca") ? EBodyRegion::Neck : Teste == TEXT("Braco") ? EBodyRegion::Arms
			: Teste == TEXT("Perna") ? EBodyRegion::Legs : Region;
	}
	LastHitLocation = Location;
	LastHitDir = Dir;
	LastHitTime = GetWorld()->GetTimeSeconds();
	if (!Wounds->CanFight())
	{
		StartRagdoll();   // nao faz nada se ja caiu
		TryDismember();
		BleedFromWound();   // no servidor o golpe chega depois do estado: o fio sai daqui
	}
}

void AEAWCharacter::TryDismember()
{
	// So o golpe que derruba arranca o membro; so visual (cada maquina faz o seu).
	if (CutBone != NAME_None || !bAnimated || !bDismemberAllowed || !AEAWBloodFX::IsGoreEnabled() || GetNetMode() == NM_DedicatedServer
		|| (!GetMesh()->IsSimulatingPhysics() && !bAnimDying) || DeathAnimKind == Death_Pescoco || DeathAnimKind == Death_Especial
		|| GetWorld()->GetTimeSeconds() - LastHitTime > 0.6f)
	{
		return;
	}
	// Lado do golpe (direita/esquerda do soldado) para bracos e pernas.
	const bool bRight = FVector::DotProduct(LastHitLocation - GetActorLocation(), GetActorRightVector()) > 0.f;
	USkeletalMesh* PieceMesh = nullptr;
	FName Bone = NAME_None;
	float Diameter = 11.f;
	switch (LastHitRegion)
	{
	case EBodyRegion::Head:
	case EBodyRegion::Neck: Bone = TEXT("neck_01"); PieceMesh = PecaCabeca; Diameter = 12.f; break;
	case EBodyRegion::Arms: if (!bArmCutAllowed) return; Bone = bRight ? TEXT("upperarm_r") : TEXT("upperarm_l"); PieceMesh = bRight ? PecaBracoD : PecaBracoE; Diameter = 10.f; break;
	case EBodyRegion::Legs: if (!bLegCutAllowed) return; Bone = bRight ? TEXT("calf_r") : TEXT("calf_l"); PieceMesh = bRight ? PecaPernaD : PecaPernaE; Diameter = 11.f; break;
	default: return;   // tronco: sem membro (corpo partido fica para canhao/golpes muito fortes)
	}
	USkeletalMeshComponent* Body = GetMesh();
	const FName Parent = Body->GetParentBone(Bone);
	if (!PieceMesh || Parent == NAME_None)
	{
		return;
	}
	CutBone = Bone;
	CutLimbAt(Bone, PieceMesh, Diameter, LastHitDir * 350.f + FVector(0.f, 0.f, 250.f), false);
}

USkeletalMeshComponent* AEAWCharacter::SpawnLimbPiece(FName Bone, USkeletalMesh* PieceMesh, const FVector& Fling)
{
	// Peca solta: mesma pose do corpo neste instante, so o membro simula (o resto da peca nao tem vertices).
	USkeletalMeshComponent* Body = GetMesh();
	USkeletalMeshComponent* Piece = NewObject<USkeletalMeshComponent>(this);
	Piece->SetSkeletalMesh(PieceMesh);
	Piece->SetPhysicsAsset(Body->GetPhysicsAsset());
	Piece->SetWorldTransform(Body->GetComponentTransform());
	Piece->SetCollisionProfileName(TEXT("Ragdoll"));
	Piece->SetCollisionResponseToChannel(ECC_Melee, ECR_Ignore);
	Piece->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Piece->RegisterComponent();
	GoreComponents.Add(Piece);

	auto InLimb = [&](FName B) { return B == Bone || Piece->BoneIsChildOf(B, Bone); };
	// Fora do membro: corpos e juntas fisicas removidos (antes ficavam cinematicos, prendiam a peca
	// no ar e empurravam o corpo caido - bug #40).
	for (FConstraintInstance* C : Piece->Constraints)
	{
		if (C && (!InLimb(C->ConstraintBone1) || !InLimb(C->ConstraintBone2)))
		{
			C->TermConstraint();
		}
	}
	for (FBodyInstance* B : Piece->Bodies)
	{
		if (B && B->BodySetup.IsValid() && !InLimb(B->BodySetup->BoneName))
		{
			B->TermBody();
		}
	}
	// A peca nao colide com corpos caidos (nasce encostada no proprio corpo; evita o "empurrao").
	Piece->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	Piece->SetAllBodiesBelowSimulatePhysics(Bone, true, true);
	Piece->SetAllBodiesBelowPhysicsBlendWeight(Bone, 1.f, false, true);
	for (FBodyInstance* B : Piece->Bodies)
	{
		if (B && B->IsValidBodyInstance() && B->BodySetup.IsValid() && InLimb(B->BodySetup->BoneName))
		{
			const FName BName = B->BodySetup->BoneName;
			B->SetBodyTransform(Body->GetSocketTransform(BName), ETeleportType::TeleportPhysics);
			B->SetLinearVelocity(Body->GetPhysicsLinearVelocity(BName) + Fling, false);
			B->LinearDamping = 0.3f;
			B->AngularDamping = 1.5f;
			B->UpdateDampingProperties();
		}
	}
	Piece->AddAngularImpulseInDegrees(FVector::CrossProduct(FVector::UpVector, Fling.GetSafeNormal2D()) * 600.f, Bone, true);

	// Limite de pecas soltas no mundo (pedido: 20 por area) - as mais antigas somem.
	static TArray<TWeakObjectPtr<USkeletalMeshComponent>> AllPieces;
	AllPieces.Add(Piece);
	while (AllPieces.Num() > 20)
	{
		if (AllPieces[0].IsValid())
		{
			AllPieces[0]->DestroyComponent();
		}
		AllPieces.RemoveAt(0);
	}
	return Piece;
}

void AEAWCharacter::HideGoreBone(FName Bone)
{
	GetMesh()->HideBoneByName(Bone, EPhysBodyOp::PBO_Term);
	HiddenBones.AddUnique(Bone);
	// o que estava preso a esse osso (marca de ferimento, mancha na farda) some junto
	auto SomeJunto = [&](USceneComponent* C)
	{
		if (C && C->GetAttachParent() == GetMesh())
		{
			const FName S = C->GetAttachSocketName();
			if (S == Bone || GetMesh()->BoneIsChildOf(S, Bone)) C->SetVisibility(false);
		}
	};
	for (UPrimitiveComponent* C : GoreComponents) SomeJunto(C);
	for (USceneComponent* C : GoreDecals) SomeJunto(C);
}

void AEAWCharacter::CutLimbAt(FName Bone, USkeletalMesh* PieceMesh, float Diameter, const FVector& Fling, bool bHeavy)
{
	UE_LOG(LogEAWCombat, Log, TEXT("%s: membro arrancado (%s)%s"), *GetName(), *Bone.ToString(), bHeavy ? TEXT(" [canhao]") : TEXT(""));
	USkeletalMeshComponent* Body = GetMesh();
	const FName Parent = Body->GetParentBone(Bone);
	const FVector CutPoint = Body->GetSocketLocation(Bone);
	const FVector OutDir = (CutPoint - Body->GetSocketLocation(Parent)).GetSafeNormal();
	USkeletalMeshComponent* Piece = SpawnLimbPiece(Bone, PieceMesh, Fling);

	// Corpo: o membro some (vertices encolhem ate a junta) e os corpos fisicos dele saem.
	HideGoreBone(Bone);

	// Tampas vermelhas nos dois lados do corte e o sangue.
	AddCap(Body, Parent, CutPoint, OutDir, Diameter);
	AddCap(Piece, Bone, CutPoint, -OutDir, Diameter);
	if (!bHeavy && Wounds && Wounds->GetLife() == EWoundLife::Incapacitated)
	{
		bHeavy = true;   // agonizando: o coto jorra e derrama os 10 s (poca grande)
	}
	if (!bHeavy)
	{
		AEAWBloodFX::Jet(GetWorld(), Body, Parent, CutPoint, OutDir + FVector(0.f, 0.f, 0.3f), 1.6f, 70.f);
		AEAWBloodFX::Jet(GetWorld(), Piece, Bone, CutPoint, -OutDir, 0.7f, 35.f);
		AEAWBloodFX::Burst(GetWorld(), CutPoint, LastHitDir + FVector(0.f, 0.f, 0.5f), 45, 380.f, this);
	}
	else
	{
		// Bala de canhao (fase 1): o coto jorra pulsando no ritmo do coracao e derrama sem parar por muito tempo; o membro
		// arrancado tambem sangra; borrifo enorme no impacto e poca grande embaixo do corpo.
		AEAWBloodFX::Jet(GetWorld(), Body, Parent, CutPoint, OutDir + FVector(0.f, 0.f, 0.35f), 9.f, 150.f, 430.f, true);
		AEAWBloodFX::Jet(GetWorld(), Body, Parent, CutPoint, OutDir, 14.f, 70.f, 70.f, false);
		AEAWBloodFX::Jet(GetWorld(), Piece, Bone, CutPoint, -OutDir, 3.5f, 60.f, 180.f, false);
		AEAWBloodFX::Burst(GetWorld(), CutPoint, Fling.GetSafeNormal() + FVector(0.f, 0.f, 0.3f), 140, 650.f, this);
		AEAWBloodFX::Pool(GetWorld(), Body, Parent, 160.f, 14.f, 0.8f);
	}
	int32 NSim = 0;
	for (FBodyInstance* B : Piece->Bodies)
	{
		NSim += B && B->IsValidBodyInstance() && B->IsInstanceSimulatingPhysics();
	}
	UE_LOG(LogEAWCombat, Log, TEXT("%s desmembrado: %s, corpos da peca simulando=%d"), *GetName(), *Bone.ToString(), NSim);
}

void AEAWCharacter::AddCap(USceneComponent* Parent, FName Bone, const FVector& Point, const FVector& Dir, float Diameter)
{
	if (!CapMesh)
	{
		return;
	}
	UStaticMeshComponent* Cap = NewObject<UStaticMeshComponent>(this);
	Cap->SetStaticMesh(CapMesh);
	if (CapMaterial)
	{
		Cap->SetMaterial(0, CapMaterial);
	}
	Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cap->SetCastShadow(false);
	Cap->RegisterComponent();
	// Disco achatado na direcao do membro (a esfera basica tem 100 cm).
	const float S = Diameter / 100.f;
	Cap->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Dir).Rotator(), Point, FVector(S, S, S * 0.35f)));
	Cap->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform, Bone);
	GoreComponents.Add(Cap);
}

// ---------------------------------------------------------------------------------------------------------------------
// Fase 1 "grande impacto" (2026-11-30): bala de canhao arranca membro / esfacela a cabeca / parte o corpo; tiro e golpe de
// corte na cabeca esfacelam. O servidor decide o resultado (MulticastGore, ReceiveBullet), cada maquina desenha.
// ---------------------------------------------------------------------------------------------------------------------
void AEAWCharacter::TesteCanhaoPernaE() { ServerTesteCanhao(0); }
void AEAWCharacter::TesteCanhaoPernaD() { ServerTesteCanhao(1); }
void AEAWCharacter::TesteCanhaoBracoE() { ServerTesteCanhao(2); }
void AEAWCharacter::TesteCanhaoBracoD() { ServerTesteCanhao(3); }
void AEAWCharacter::TesteCanhaoCabeca() { ServerTesteCanhao(4); }
void AEAWCharacter::TesteCanhaoTronco() { ServerTesteCanhao(5); }

void AEAWCharacter::ServerTesteCanhao_Implementation(uint8 Alvo)
{
#if !UE_BUILD_SHIPPING
	static const TCHAR* Nomes[] = { TEXT("PernaE"), TEXT("PernaD"), TEXT("BracoE"), TEXT("BracoD"), TEXT("Cabeca"), TEXT("Tronco") };
	// o soldado mais perto (ate 30 m) que ainda esta de pe
	AEAWCharacter* Best = nullptr; float BestD = 3000.f;
	for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == this || !It->GetWounds() || !It->GetWounds()->CanFight()) continue;
		const float D = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (D < BestD) { BestD = D; Best = *It; }
	}
	if (AEAWGameMode* GM = GetWorld()->GetAuthGameMode<AEAWGameMode>())
	{
		if (Best) GM->FireCannonAt(Best, Nomes[FMath::Min<uint8>(Alvo, 5)]);
		else UE_LOG(LogEAWCombat, Log, TEXT("teste canhao: nenhum soldado de pe por perto"));
	}
#endif
}

uint8 AEAWCharacter::GoreForBone(FName Bone)
{
	const FString B = Bone.ToString();
	if (Bone == NAME_None || B.IsEmpty()) return Gore_ShatterTorso;
	if (B.StartsWith(TEXT("head")) || B.StartsWith(TEXT("neck"))) return Gore_ShatterHead;
	if (B.StartsWith(TEXT("spine")) || B.StartsWith(TEXT("clavicle")) || B == TEXT("pelvis") || B == TEXT("root")) return Gore_ShatterTorso;
	return Gore_Sever;   // braco, antebraco, mao, dedos, coxa, canela, pe
}

void AEAWCharacter::MulticastGore_Implementation(uint8 Kind, FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir, float Force)
{
	ApplyGore(Kind, Bone, Point, Dir, Force);
}

void AEAWCharacter::ApplyGore(uint8 Kind, FName Bone, const FVector& Point, const FVector& Dir, float Force)
{
	LastHitDir = Dir.GetSafeNormal2D();
	LastHitLocation = Point;
	LastHitTime = GetWorld()->GetTimeSeconds();
	// Membro arrancado (canhao) = agonia animada. O servidor ja marcou (EnterAgony); o cliente marca aqui pelo proprio
	// resultado, porque este multicast pode chegar antes da marca replicada.
	if (Kind == Gore_Sever && bAnimated && AnimAgoniaQueda && !bAnimDying && !GetMesh()->IsSimulatingPhysics() && Wounds->GetLife() != EWoundLife::Dead)
	{
		DeathAnimKind = Death_Agonia;
	}
	if (Kind == Gore_ShatterTorso)
	{
		GoLimp();   // corpo partido: a fisica cuida das metades (agonizando ou nao)
	}
	if (Kind != Gore_Sever)
	{
		bGoreDeath = true;   // esfacelamento: o sangue e o do proprio efeito (sem o fio do ferimento)
	}
	StartRagdoll();   // o impacto mata: o corpo cai (nao faz nada se ja caiu); com a marca, toca a animacao
	const bool bVisual = bAnimated && AEAWBloodFX::IsGoreEnabled() && GetNetMode() != NM_DedicatedServer && (GetMesh()->IsSimulatingPhysics() || bAnimDying);
	if (bVisual)
	{
		const FVector Fling = Dir.GetSafeNormal() * FMath::Min(Force * 0.03f, 900.f) + FVector(0.f, 0.f, 220.f);
		switch (Kind)
		{
		case Gore_Sever:
		{
			if (CutBone != NAME_None) break;
			const FString B = Bone.ToString();
			const bool bLeft = B.EndsWith(TEXT("_l"));
			FName Root; USkeletalMesh* Piece = nullptr; float Diam = 11.f;
			if (B.StartsWith(TEXT("thigh"))) { Root = bLeft ? TEXT("thigh_l") : TEXT("thigh_r"); Piece = bLeft ? PecaCoxaE : PecaCoxaD; Diam = 15.f; }
			else if (B.StartsWith(TEXT("calf")) || B.StartsWith(TEXT("foot")) || B.StartsWith(TEXT("ball"))) { Root = bLeft ? TEXT("calf_l") : TEXT("calf_r"); Piece = bLeft ? PecaPernaE : PecaPernaD; }
			else { Root = bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"); Piece = bLeft ? PecaBracoE : PecaBracoD; Diam = 11.f; }
			if (Piece && GetMesh()->GetBoneIndex(Root) != INDEX_NONE)
			{
				CutBone = Root;
				CutLimbAt(Root, Piece, Diam, Fling, true);
			}
			break;
		}
		case Gore_ShatterHead: ShatterHead(Point, Dir, Force); break;
		case Gore_ShatterTorso: ShatterTorso(Point, Dir, Force); break;
		default: break;
		}
	}
	if (GetMesh()->IsSimulatingPhysics())
	{
		// O resto do corpo e jogado na direcao da bala (o quadril leva o empurrao principal).
		// A bala atravessa o membro e passa pouca forca ao corpo (ele cai, nao voa); partir o tronco empurra mais.
		const float K = Kind == Gore_ShatterTorso ? 0.012f : Kind == Gore_ShatterHead ? 0.005f : 0.003f;
		GetMesh()->AddImpulseToAllBodiesBelow(Dir.GetSafeNormal() * FMath::Min(Force * K, 450.f) + FVector(0.f, 0.f, 60.f), TEXT("pelvis"), true, true);
	}
}

void AEAWCharacter::SpawnFragments(const FString& Part, FName RefBone, const FVector& Dir, float Speed)
{
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Bi = Body->GetBoneIndex(RefBone);
	if (Bi == INDEX_NONE || !Body->SkeletalMesh || !Body->GetComponentSpaceTransforms().IsValidIndex(Bi)) return;
	// Os pedacos foram exportados na pose de repouso (origem = origem do personagem): nascem no lugar do osso com a variacao
	// dele desde o repouso (repouso^-1 * pose atual * componente no mundo).
	const FTransform RefCS = FAnimationRuntime::GetComponentSpaceTransformRefPose(Body->SkeletalMesh->GetRefSkeleton(), Bi);
	const FTransform T = RefCS.Inverse() * Body->GetComponentSpaceTransforms()[Bi] * Body->GetComponentTransform();
	const FVector Center = Body->GetSocketLocation(RefBone);
	const FString Code = Nacao == 1 ? TEXT("GB") : TEXT("FR");
	static TArray<TWeakObjectPtr<UStaticMeshComponent>> AllFrags;
	int32 N = 0;
	for (int32 k = -1; k < 48; ++k)
	{
		FString Name;
		if (k < 0) { if (Part == TEXT("Cabeca")) Name = FString::Printf(TEXT("SM_Frag_%s_Chapeu"), *Code); else continue; }
		else Name = FString::Printf(TEXT("SM_Frag_%s_%s_%02d"), *Code, *Part, k);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Personagem/Fardas/Fragmentos/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M) { if (k >= 0) break; continue; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(M);
		C->SetWorldTransform(T);
		C->SetCollisionProfileName(TEXT("PhysicsActor"));
		C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Melee, ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		C->RegisterComponent();
		C->SetSimulatePhysics(true);
		C->SetLinearDamping(0.15f);
		C->SetAngularDamping(0.6f);
		const FVector Mid = C->Bounds.Origin;
		const FVector Radial = (Mid - Center).GetSafeNormal();
		const bool bHat = k < 0;
		const FVector V = Dir.GetSafeNormal() * Speed * FMath::FRandRange(0.45f, 1.f) + Radial * Speed * FMath::FRandRange(0.35f, 0.8f)
			+ FVector(0.f, 0.f, FMath::FRandRange(150.f, 420.f) + (bHat ? 250.f : 0.f));
		C->SetPhysicsLinearVelocity(V);
		C->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(200.f, 900.f));
		GoreComponents.Add(C);
		AllFrags.Add(C);
		if (!bHat)
		{
			// cada pedaco sai soltando sangue (fio que acompanha o pedaco)
			AEAWBloodFX::Jet(GetWorld(), C, NAME_None, Mid, -V.GetSafeNormal() + FVector(0.f, 0.f, 0.2f), 1.4f, 30.f, 120.f, false);
		}
		++N;
	}
	while (AllFrags.Num() > 120)
	{
		if (AllFrags[0].IsValid()) AllFrags[0]->DestroyComponent();
		AllFrags.RemoveAt(0);
	}
	UE_LOG(LogEAWCombat, Log, TEXT("%s: %d pedacos (%s)"), *GetName(), N, *Part);
}

void AEAWCharacter::AddScreenGore(float Amount)
{
	if (!AEAWBloodFX::IsGoreEnabled()) return;
	ScreenSplats.Reset();
	ScreenGoreAge = 0.f;
	DamageFlash = FMath::Min(1.f, DamageFlash + 0.5f * Amount);
	// respingos grandes nas bordas e alguns no meio; pedacos de carne pequenos e escuros que escorrem
	const int32 NSplat = FMath::RoundToInt(5.f + 7.f * Amount), NChunk = FMath::RoundToInt(4.f + 8.f * Amount);
	for (int32 i = 0; i < NSplat; ++i)
	{
		const bool bEdge = FMath::FRand() < 0.65f;
		FVector2D P(FMath::FRand(), FMath::FRand());
		if (bEdge) { if (FMath::FRand() < 0.5f) P.X = FMath::FRand() < 0.5f ? FMath::FRandRange(0.f, 0.18f) : FMath::FRandRange(0.82f, 1.f);
			else P.Y = FMath::FRand() < 0.5f ? FMath::FRandRange(0.f, 0.2f) : FMath::FRandRange(0.8f, 1.f); }
		FEAWScreenSplat Sp{ P, FMath::FRandRange(0.18f, 0.42f) * (0.7f + 0.3f * Amount), FMath::FRandRange(0.f, 360.f), (uint8)FMath::RandRange(0, 2),
			FLinearColor(FMath::FRandRange(0.30f, 0.48f), 0.015f, 0.01f, FMath::FRandRange(0.75f, 0.95f)), FMath::FRandRange(0.004f, 0.02f) };
		// a maioria dos respingos escorre: um fio desce pela tela, rapido no comeco e freando (o sangue engrossa)
		if (FMath::FRand() < 0.7f)
		{
			Sp.DripSpeed = FMath::FRandRange(0.06f, 0.16f);
			Sp.DripMax = FMath::FRandRange(0.12f, 0.38f);
			Sp.DripW = FMath::FRandRange(0.010f, 0.024f);
		}
		ScreenSplats.Add(Sp);
	}
	for (int32 i = 0; i < NChunk; ++i)
	{
		const bool bFlesh = FMath::FRand() < 0.35f;   // carne/osso (mais claro) ou coagulo (escuro)
		ScreenSplats.Add({ FVector2D(FMath::FRandRange(0.08f, 0.92f), FMath::FRandRange(0.1f, 0.85f)), FMath::FRandRange(0.025f, 0.06f),
			FMath::FRandRange(0.f, 360.f), (uint8)FMath::RandRange(0, 2),
			bFlesh ? FLinearColor(0.55f, 0.18f, 0.15f, 1.f) : FLinearColor(0.16f, 0.01f, 0.01f, 1.f), FMath::FRandRange(0.03f, 0.09f) });
	}
	UE_LOG(LogEAWCombat, Log, TEXT("%s: sangue e pedacos na tela (%.2f)"), *GetName(), Amount);
}

void AEAWCharacter::SplashNearbyCameras(const FVector& Center, float Radius, float Amount)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController()) continue;
		AEAWCharacter* C = Cast<AEAWCharacter>(PC->GetPawn());
		if (!C || C == this || !C->GetWounds() || !C->GetWounds()->CanFight()) continue;
		FVector Eye; FRotator ViewRot;
		PC->GetPlayerViewPoint(Eye, ViewRot);
		const float D = FVector::Dist(C->GetActorLocation(), Center);
		if (D > Radius) continue;
		// mais perto = mais sangue; de costas para a explosao, menos
		const float Facing = FVector::DotProduct(ViewRot.Vector(), (Center - Eye).GetSafeNormal()) > -0.2f ? 1.f : 0.5f;
		C->AddScreenGore(Amount * (1.f - 0.5f * D / Radius) * Facing);
	}
}

void AEAWCharacter::ShatterHead(const FVector& Point, const FVector& Dir, float Force)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (HiddenBones.Contains(TEXT("head")) || CutBone == TEXT("neck_01") || Body->GetBoneIndex(TEXT("head")) == INDEX_NONE) return;
	const FVector HeadJoint = Body->GetSocketLocation(TEXT("head"));
	const FVector NeckDir = (HeadJoint - Body->GetSocketLocation(TEXT("neck_01"))).GetSafeNormal();
	UE_LOG(LogEAWCombat, Log, TEXT("%s: cabeca esfacelada (forca %.0f)"), *GetName(), Force);
	SpawnFragments(TEXT("Cabeca"), TEXT("head"), Dir, FMath::Clamp(Force * 0.012f, 300.f, 520.f));
	HideGoreBone(TEXT("head"));
	CutBone = TEXT("head");
	AddCap(Body, TEXT("neck_01"), HeadJoint, NeckDir, 12.f);
	// Explosao (filetes longos para cima e para os lados, nevoa), o pescoco jorrando no ritmo do coracao e derramando, poca.
	AEAWBloodFX::Burst(GetWorld(), HeadJoint, Dir.GetSafeNormal() * 0.6f + NeckDir, 170, 720.f, this);
	AEAWBloodFX::Burst(GetWorld(), HeadJoint, NeckDir + FVector(0.f, 0.f, 0.4f), 90, 520.f, this);
	AEAWBloodFX::Jet(GetWorld(), Body, TEXT("neck_01"), HeadJoint, NeckDir, 9.f, 160.f, 460.f, true);
	AEAWBloodFX::Jet(GetWorld(), Body, TEXT("neck_01"), HeadJoint, NeckDir * 0.4f, 14.f, 70.f, 60.f, false);
	AEAWBloodFX::Pool(GetWorld(), Body, TEXT("neck_01"), 170.f, 14.f, 0.9f);
	SplashNearbyCameras(HeadJoint, 250.f, 1.f);   // raio pequeno (pedido do usuario)
}

void AEAWCharacter::ShatterTorso(const FVector& Point, const FVector& Dir, float Force)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (HiddenBones.Contains(TEXT("spine_01")) || Body->GetBoneIndex(TEXT("spine_01")) == INDEX_NONE) return;
	UE_LOG(LogEAWCombat, Log, TEXT("%s: corpo partido (forca %.0f)"), *GetName(), Force);
	const FVector D = Dir.GetSafeNormal();
	const FVector Side = FVector::CrossProduct(D, FVector::UpVector).GetSafeNormal();
	const float Spd = FMath::Clamp(Force * 0.015f, 350.f, 650.f);
	const FVector WaistPoint = Body->GetSocketLocation(TEXT("spine_01"));
	// Cabeca e bracos saem inteiros para lados diferentes; o tronco vira pedacos; quadril e pernas ficam (o corpo).
	USkeletalMeshComponent* Head = PecaCabeca ? SpawnLimbPiece(TEXT("neck_01"), PecaCabeca, D * Spd + FVector(0.f, 0.f, 550.f)) : nullptr;
	USkeletalMeshComponent* ArmL = PecaBracoE ? SpawnLimbPiece(TEXT("upperarm_l"), PecaBracoE, D * Spd * 0.7f - Side * 350.f + FVector(0.f, 0.f, 380.f)) : nullptr;
	USkeletalMeshComponent* ArmR = PecaBracoD ? SpawnLimbPiece(TEXT("upperarm_r"), PecaBracoD, D * Spd * 0.7f + Side * 350.f + FVector(0.f, 0.f, 380.f)) : nullptr;
	SpawnFragments(TEXT("Tronco"), TEXT("spine_03"), D, Spd);
	HideGoreBone(TEXT("spine_01"));
	CutBone = TEXT("spine_01");
	AddCap(Body, TEXT("pelvis"), WaistPoint, FVector::UpVector, 24.f);
	if (Head)
	{
		const FVector P = Head->GetSocketLocation(TEXT("neck_01"));
		AddCap(Head, TEXT("neck_01"), P, -FVector::UpVector, 11.f);
		AEAWBloodFX::Jet(GetWorld(), Head, TEXT("neck_01"), P, -FVector::UpVector, 3.f, 60.f, 160.f, false);
	}
	if (ArmL) AEAWBloodFX::Jet(GetWorld(), ArmL, TEXT("upperarm_l"), ArmL->GetSocketLocation(TEXT("upperarm_l")), -FVector::UpVector, 3.f, 50.f, 150.f, false);
	if (ArmR) AEAWBloodFX::Jet(GetWorld(), ArmR, TEXT("upperarm_r"), ArmR->GetSocketLocation(TEXT("upperarm_r")), -FVector::UpVector, 3.f, 50.f, 150.f, false);
	// muito sangue: borrifo enorme na direcao da bala, a cintura jorrando e derramando, poca grande
	AEAWBloodFX::Burst(GetWorld(), WaistPoint + FVector(0.f, 0.f, 25.f), D + FVector(0.f, 0.f, 0.3f), 260, 850.f, this);
	AEAWBloodFX::Burst(GetWorld(), WaistPoint + FVector(0.f, 0.f, 25.f), FVector(0.f, 0.f, 1.f), 120, 500.f, this);
	AEAWBloodFX::Jet(GetWorld(), Body, TEXT("pelvis"), WaistPoint, FVector::UpVector, 10.f, 180.f, 380.f, true);
	AEAWBloodFX::Jet(GetWorld(), Body, TEXT("pelvis"), WaistPoint, FVector(0.f, 0.f, 0.3f), 15.f, 90.f, 70.f, false);
	AEAWBloodFX::Pool(GetWorld(), Body, TEXT("pelvis"), 220.f, 16.f, 0.6f);
	SplashNearbyCameras(WaistPoint, 400.f, 1.4f);   // raio um pouco maior
}

void AEAWCharacter::ClearGore()
{
	for (UPrimitiveComponent* C : GoreComponents)
	{
		if (C)
		{
			C->DestroyComponent();
		}
	}
	GoreComponents.Reset();
	for (USceneComponent* C : GoreDecals)
	{
		if (C)
		{
			C->DestroyComponent();
		}
	}
	GoreDecals.Reset();
	bWoundBled = false;
	bGoreDeath = false;
	bLastHitBlunt = false;
	if (CutBone != NAME_None)
	{
		GetMesh()->UnHideBoneByName(CutBone);
		CutBone = NAME_None;
	}
	for (const FName& B : HiddenBones)
	{
		GetMesh()->UnHideBoneByName(B);
	}
	HiddenBones.Reset();
	LastHitTime = -100.f;
}

void AEAWCharacter::ApplyLifeVisuals()
{
	if (bAnimated)
	{
		if (!Wounds->CanFight())
		{
			StartRagdoll();
		}
		return;
	}
	switch (Wounds->GetLife())
	{
	case EWoundLife::Dead:
		BodyMesh->SetRelativeLocationAndRotation(BodyMeshBaseLocation + FVector(0.f, 0.f, -70.f), FRotator(90.f, 0.f, 0.f));
		break;
	case EWoundLife::Incapacitated:
		BodyMesh->SetRelativeLocationAndRotation(BodyMeshBaseLocation + FVector(0.f, 0.f, -40.f), FRotator(45.f, 0.f, 0.f));
		break;
	default:
		BodyMesh->SetRelativeLocationAndRotation(BodyMeshBaseLocation, FRotator::ZeroRotator);
		break;
	}
}

void AEAWCharacter::ResetSoldier()
{
	if (!HasAuthority())
	{
		return;
	}
	Wounds->ResetWounds();
	Combat->ResetCombat();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	const bool bHadCut = CutBone != NAME_None || HiddenBones.Num() > 0;
	ClearGore();
	WoundMarks = 0;
	Firearm->ResetFirearm();
	bDeathBegun = false;
	DeathAnimKind = 0;
	AEAWBloodFX::ClearStainsOf(this);
	EndAnimDeath();
	AttachWeaponToSkeleton();
	if (bAnimated && GetMesh()->IsSimulatingPhysics())
	{
		GetMesh()->SetSimulatePhysics(false);
		if (bHadCut)
		{
			GetMesh()->RecreatePhysicsState();   // os corpos do membro cortado foram removidos
		}
		GetMesh()->SetCollisionProfileName(TEXT("CharacterMesh"));
		GetMesh()->SetCollisionResponseToChannel(ECC_Melee, ECR_Ignore);
		GetMesh()->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -88.f), FRotator(0.f, -90.f, 0.f));
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (bFirstPersonActive)
		{
			FirstPersonMesh->SetVisibility(true);
			GetMesh()->SetOwnerNoSee(true);
		}
		for (UCapsuleComponent* Hitbox : Hitboxes)
		{
			Hitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Hitbox->SetHiddenInGame(!bShowHitboxes);
		}
	}
	ApplyLifeVisuals();
}

void AEAWCharacter::DrawDebugHud()
{
	if (!GEngine)
	{
		return;
	}

	static const TCHAR* StateNames[] = { TEXT("Guarda"), TEXT("Preparacao"), TEXT("GOLPE"), TEXT("Recuperacao"),
		TEXT("PARRY"), TEXT("Recup. parry"), TEXT("Finta"), TEXT("Atordoado"), TEXT("Fora de combate") };
	static const TCHAR* DirNames[] = { TEXT("corte esq."), TEXT("corte dir."), TEXT("de cima"), TEXT("estocada"), TEXT("ESPECIAL") };
	static const TCHAR* LifeNames[] = { TEXT("Saudavel"), TEXT("Ferido"), TEXT("Incapacitado"), TEXT("Morto") };

	const int32 StateIdx = FMath::Clamp(static_cast<int32>(Combat->GetState()), 0, 8);
	const int32 DirIdx = FMath::Clamp(static_cast<int32>(Combat->GetDirection()), 0, 3);
	const int32 LifeIdx = FMath::Clamp(static_cast<int32>(Wounds->GetLife()), 0, 3);

	GEngine->AddOnScreenDebugMessage(1001, 0.f, FColor::White, FString::Printf(
		TEXT("VOCE  %s (%s)  stamina %.0f  |  %s, ferimentos %d%s"),
		StateNames[StateIdx], DirNames[DirIdx], Combat->GetStamina(), LifeNames[LifeIdx], Wounds->GetNonVitalWounds(),
		Combat->HasRiposte() ? TEXT("  |  CONTRA-ATAQUE!") : TEXT("")));
	if (IsFirearmWeapon(CurrentWeapon))
	{
		static const TCHAR* FireNames[] = { TEXT("guarda"), TEXT("erguendo"), TEXT("MIRANDO"), TEXT("DISPARO"), TEXT("baixando"), TEXT("CARREGANDO") };
		static const TCHAR* StageNames[] = { TEXT("escorva"), TEXT("polvora e bala"), TEXT("tirar vareta"), TEXT("socar"), TEXT("guardar vareta"), TEXT("armar o cao") };
		const int32 Fs = FMath::Clamp(static_cast<int32>(Firearm->GetState()), 0, 5);
		FString Line = FString::Printf(TEXT("%s %s  |  %s  |  %s"), CurrentWeapon == EEAWWeapon::Pistola ? TEXT("PISTOLA") : TEXT("MOSQUETE"), CurrentWeapon == EEAWWeapon::Pistola ? TEXT("") : bBayonet ? TEXT("[X] COMBATE (baioneta)") : TEXT("[X] TIRO"),
			Firearm->IsLoaded() ? TEXT("CARREGADO") : TEXT("descarregado (R)"), FireNames[Fs]);
		if (Firearm->GetState() == EFirearmState::Reloading)
		{
			const bool bP = CurrentWeapon == EEAWWeapon::Pistola;
			static const TCHAR* PStageNames[] = { TEXT("escorva"), TEXT("polvora e bala"), TEXT("socar"), TEXT("vareta e cao"), TEXT("guarda") };
			Line += FString::Printf(TEXT(" %d/%d: %s"), Firearm->GetStage() + 1, Firearm->NumStages(), bP ? PStageNames[FMath::Clamp<int32>(Firearm->GetStage(), 0, 4)] : StageNames[FMath::Clamp<int32>(Firearm->GetStage(), 0, 5)]);
		}
		GEngine->AddOnScreenDebugMessage(1004, 0.f, FColor(255, 220, 120), Line);
	}

	// Adversario mais proximo
	AEAWCharacter* Nearest = nullptr;
	float NearestDist = 600.f;
	for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == this)
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (Dist < NearestDist)
		{
			NearestDist = Dist;
			Nearest = *It;
		}
	}
	if (Nearest)
	{
		const int32 OState = FMath::Clamp(static_cast<int32>(Nearest->Combat->GetState()), 0, 8);
		const int32 ODir = FMath::Clamp(static_cast<int32>(Nearest->Combat->GetDirection()), 0, 3);
		const int32 OLife = FMath::Clamp(static_cast<int32>(Nearest->Wounds->GetLife()), 0, 3);
		GEngine->AddOnScreenDebugMessage(1002, 0.f, FColor::Yellow, FString::Printf(
			TEXT("OPONENTE  %s (%s)  stamina %.0f  |  %s, ferimentos %d  |  %.0f cm"),
			StateNames[OState], DirNames[ODir], Nearest->Combat->GetStamina(), LifeNames[OLife],
			Nearest->Wounds->GetNonVitalWounds(), NearestDist));
	}

	GEngine->AddOnScreenDebugMessage(1003, 0.f, FColor(160, 160, 160), TEXT(
		"LMB corte | E/roda cima: de cima | C/roda baixo: estocada | RMB parry | Q finta | B novo bot | H hitboxes | console: EAWReset"));
}

// ---------------------------------------------------------------------------
// Armas: mosquete (tiro / combate com a tecla X) e sabre
// ---------------------------------------------------------------------------

void AEAWCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (Cast<APlayerController>(NewController))
	{
		FString Arma;
		FParse::Value(FCommandLine::Get(), TEXT("EAWArma="), Arma);
		// Duas armas: mosquete + uma de corpo a corpo (padrao sabre). -EAWArma=Faca|Machado|Sabre comeca com ela na mao.
		const EEAWWeapon Melee = Arma == TEXT("Faca") ? EEAWWeapon::Faca : Arma == TEXT("Machado") ? EEAWWeapon::Machado : EEAWWeapon::Sabre;
		if (Arma == TEXT("Pistola")) { EquipWeapon(EEAWWeapon::Sabre); EquipWeapon(EEAWWeapon::Pistola); }   // teste: pistola na vaga 1
		else if (Arma == TEXT("Desarmado")) { EquipWeapon(EEAWWeapon::Mosquete); EquipWeapon(EEAWWeapon::Sabre); EquipWeapon(EEAWWeapon::Desarmado); }
		else if (Arma.IsEmpty()) { EquipWeapon(Melee); EquipWeapon(EEAWWeapon::Mosquete); }
		else { EquipWeapon(EEAWWeapon::Mosquete); EquipWeapon(Melee); }
		if (CurrentWeapon == EEAWWeapon::Mosquete && FParse::Param(FCommandLine::Get(), TEXT("EAWBaioneta")))
		{
			bBayonet = true;   // teste: comeca no modo combate (como se tivesse apertado X)
			OnRep_Weapon();
		}
	}
	else
	{
		// Bots lutam corpo a corpo; teste: -EAWArmaBot=Mosquete (baioneta), Faca, Machado ou Misto (cada bot uma).
		FString Arma;
		FParse::Value(FCommandLine::Get(), TEXT("EAWArmaBot="), Arma);
		static int32 BotCount = 0;
		if (Arma == TEXT("Misto"))
		{
			static const TCHAR* Ordem[] = { TEXT("Machado"), TEXT("Faca"), TEXT("Mosquete"), TEXT("Sabre") };
			Arma = Ordem[BotCount % 4];
		}
		++BotCount;
		const EEAWWeapon W = Arma == TEXT("Mosquete") ? EEAWWeapon::Mosquete : Arma == TEXT("Faca") ? EEAWWeapon::Faca
			: Arma == TEXT("Machado") ? EEAWWeapon::Machado : Arma == TEXT("Desarmado") ? EEAWWeapon::Desarmado : EEAWWeapon::Sabre;
		EquipWeapon(EEAWWeapon::Mosquete);   // todo soldado tem o mosquete
		if (W == EEAWWeapon::Desarmado) { EquipWeapon(EEAWWeapon::Sabre); bBotFists = true; }
		EquipWeapon(W);
		if (W == EEAWWeapon::Mosquete)
		{
			bBayonet = true;
			OnRep_Weapon();
		}
	}
}

void AEAWCharacter::EquipWeapon(EEAWWeapon NewWeapon)
{
	if (!HasAuthority())
	{
		return;
	}
	if (IsFirearmWeapon(CurrentWeapon) && NewWeapon != CurrentWeapon)
	{
		Firearm->RequestCancel();
	}
	CurrentWeapon = NewWeapon;
	// A arma em uso ocupa a vaga dela: fogo (mosquete/pistola) ou corpo a corpo (sabre/faca/machado).
	if (IsFirearmWeapon(NewWeapon)) PrimaryWeapon = NewWeapon; else if (NewWeapon != EEAWWeapon::Desarmado) SecondaryWeapon = NewWeapon;
	Combat->ResetCombat();
	bBayonet = false;
	OnRep_Weapon();
	UE_LOG(LogEAWCombat, Log, TEXT("%s arma: %s"), *GetName(), NewWeapon == EEAWWeapon::Mosquete ? TEXT("mosquete") : NewWeapon == EEAWWeapon::Pistola ? TEXT("pistola") : NewWeapon == EEAWWeapon::Faca ? TEXT("faca") : NewWeapon == EEAWWeapon::Machado ? TEXT("machado") : NewWeapon == EEAWWeapon::Desarmado ? TEXT("desarmado") : TEXT("sabre"));
}

void AEAWCharacter::OnRep_Weapon()
{
	if (CurrentWeapon != LastShownWeapon)
	{
		// Arma branca com animacao de sacar (referencia): saca a arma. Fogo/punhos: a nova arma sobe de baixo da tela.
		const bool bDraw = CombatAnim(FamilyPrefix() + TEXT("Sacar"), false) != nullptr;
		if (!bDraw && IsLocallyControlled() && IsPlayerControlled()) SwitchDip = 1.f;
		LastShownWeapon = CurrentWeapon;
		ApplyWeaponVisuals();
		if (bDraw && bAnimated)
		{
			PlaySwitchAnim(false);
		}
		return;
	}
	ApplyWeaponVisuals();
}

void AEAWCharacter::ApplyWeaponVisuals()
{
	USkeletalMesh* M = CurrentWeapon == EEAWWeapon::Pistola ? MeshPistola : CurrentWeapon == EEAWWeapon::Mosquete ? MeshMosquete : CurrentWeapon == EEAWWeapon::Faca ? MeshFaca
		: CurrentWeapon == EEAWWeapon::Machado ? MeshMachado : MeshSabre;
	ApplyWeaponCombatConfig();
	ApplyFirearmConfig();
	if (M && WeaponTP->SkeletalMesh != M)
	{
		WeaponTP->SetSkeletalMesh(M);
		WeaponFP->SetSkeletalMesh(M);
		if (WeaponTP->GetAttachParent() == GetMesh())
		{
			WeaponTP->SetMasterPoseComponent(GetMesh(), true);   // forca: trocar a malha exige refazer o mapa de ossos
		}
		WeaponFP->SetMasterPoseComponent(FirstPersonMesh, true);
	}
	const bool bDown = GetMesh()->IsSimulatingPhysics();
	const bool bFistsNow = CurrentWeapon == EEAWWeapon::Desarmado;
	WeaponFP->SetVisibility(bFirstPersonActive && !bDown && !bFistsNow);
	if (!bDown)
	{
		WeaponTP->SetVisibility(!bFistsNow);   // desarmado: sem arma na mao
	}
	if (UEAWAnimInstance* AnimLayers = Cast<UEAWAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		AnimLayers->bAllowUpperRun = !IsFirearmWeapon(CurrentWeapon);   // correr com a arma curta no ombro
	}
	ApplyFirstPersonLayout();
	if (!bAnimated || bDown)
	{
		return;
	}
	if (IsFirearmWeapon(CurrentWeapon))
	{
		HandleFirearmState(Firearm->GetState(), Firearm->GetStage());
	}
	else
	{
		HandleCombatState(Combat->GetState(), Combat->GetDirection());
	}
}

void AEAWCharacter::ApplyFirstPersonLayout()
{
	if (!bFirstPersonActive)
	{
		return;
	}
	if (IsFirearmWeapon(CurrentWeapon))   // mosquete e pistola: corpo igual ao de 3a pessoa, mira com o olho
	{
		// Mosquete: corpo de 1a pessoa igual ao de 3a em relacao a camera (camera 6 cm a frente do centro).
		// A mira encosta o rosto na coronha (a camera vai ate o olho, ver UpdateFirearmView).
		FPBase = FTransform(FRotator(0.f, -90.f, 0.f), FVector(-6.f, 0.f, -158.f));
	}
	else
	{
		// Sabre: bracos inclinados e deslocados para as maos aparecerem.
		const FTransform Base(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -158.f));
		FPBase = Base * FTransform(FRotator(FPPitch, 0.f, 0.f)) * FTransform(FPOffset);
	}
	FirstPersonMesh->SetRelativeTransform(FPBase);
}

void AEAWCharacter::AttachWeaponToHand(USceneComponent* HandOwner)
{
	if (!WeaponTP->SkeletalMesh || !HandOwner)
	{
		return;
	}
	if (WeaponTP->MasterPoseComponent.IsValid())
	{
		// Sem a pose do corpo, a malha da arma volta a pose de referencia: posiciona o componente para que
		// o osso da arma fique exatamente onde estava.
		const FName Bone = CurrentWeapon == EEAWWeapon::Mosquete ? FName(TEXT("arma")) : CurrentWeapon == EEAWWeapon::Pistola ? FName(TEXT("pistola")) : FName(TEXT("weapon_r"));
		const FReferenceSkeleton& Ref = WeaponTP->SkeletalMesh->GetRefSkeleton();
		const int32 Idx = Ref.FindBoneIndex(Bone);
		if (Idx == INDEX_NONE)
		{
			return;
		}
		const FTransform BoneWorld = GetMesh()->GetSocketTransform(Bone);
		const FTransform RefCS = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Idx);
		WeaponTP->SetMasterPoseComponent(nullptr);
		WeaponTP->SetWorldTransform(RefCS.Inverse() * BoneWorld);
	}
	WeaponTP->AttachToComponent(HandOwner, FAttachmentTransformRules::KeepWorldTransform, TEXT("hand_r"));
	WeaponTP->SetOwnerNoSee(false);
}

void AEAWCharacter::AttachWeaponToSkeleton()
{
	WeaponTP->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetIncludingScale);
	WeaponTP->SetRelativeTransform(FTransform::Identity);
	WeaponTP->SetMasterPoseComponent(GetMesh(), true);   // forca: trocar a malha exige refazer o mapa de ossos
	WeaponTP->SetOwnerNoSee(bFirstPersonActive);
	WeaponTP->SetVisibility(CurrentWeapon != EEAWWeapon::Desarmado);
	ApplyWeaponVisuals();
}

void AEAWCharacter::HandleFirearmState(EFirearmState NewState, uint8 Stage)
{
	if (!bAnimated || !IsFirearmWeapon(CurrentWeapon) || !Wounds->CanFight() || GetMesh()->IsSimulatingPhysics())
	{
		return;
	}
	auto Len = [](UAnimSequence* A) { return A ? A->SequenceLength : 0.f; };
	const FFirearmConfig& C = Firearm->Config;
	const bool bP = CurrentWeapon == EEAWWeapon::Pistola;
	UAnimSequence* Guarda = bP ? AnimPGuarda : AnimMGuarda;    UAnimSequence* GuardaFP = bP ? AnimPGuardaFP : AnimMGuardaFP;
	UAnimSequence* Erguer = bP ? AnimPErguer : AnimMErguer;    UAnimSequence* ErguerFP = bP ? AnimPErguerFP : AnimMErguerFP;
	UAnimSequence* Mira = bP ? AnimPMira : AnimMMira;          UAnimSequence* MiraFP = bP ? AnimPMiraFP : AnimMMiraFP;
	UAnimSequence* Tiro = bP ? AnimPTiro : AnimMTiro;          UAnimSequence* TiroFP = bP ? AnimPTiroFP : AnimMTiroFP;
	UAnimSequence* Baixar = bP ? AnimPBaixar : AnimMBaixar;    UAnimSequence* BaixarFP = bP ? AnimPBaixarFP : AnimMBaixarFP;
	UAnimSequence* Recarga = bP ? AnimPRecarga : AnimMRecarga; UAnimSequence* RecargaFP = bP ? AnimPRecargaFP : AnimMRecargaFP;
	if (bBayonet && !bP)
	{
		// Baioneta: quem anima e o combate (guarda diagonal do video x1). Antes tocava a pose do tiro ate o 1o golpe.
		HandleCombatState(Combat->GetState(), Combat->GetDirection());
		return;
	}
	switch (NewState)
	{
	case EFirearmState::Lowered:
		if (bRunPose)
		{
			UAnimSequence* RunFP = CombatAnim(FamilyPrefix() + TEXT("Correr"), true);
			if (UAnimSequence* Run = CombatAnim(FamilyPrefix() + TEXT("Correr"), false))
			{
				PlaySegment(Run, 0.f, Len(Run), Len(Run), true, RunFP);   // correndo: pela lanca da referencia
				break;
			}
		}
		PlaySegment(Guarda, 0.f, Len(Guarda), Len(Guarda), true, GuardaFP);
		break;
	case EFirearmState::Raising:
		PlaySegment(Erguer, 0.f, Len(Erguer), C.AimInTime, false, ErguerFP);
		break;
	case EFirearmState::Aiming:
		if (Firearm->IsLoaded()) PlaySegment(Mira, 0.f, Len(Mira), Len(Mira), true, MiraFP);
		else PlaySegment(Tiro, Len(Tiro) - 0.02f, Len(Tiro), 1.f, true, TiroFP);   // depois do tiro, segura a pose final
		break;
	case EFirearmState::Firing:
		PlaySegment(Tiro, 0.f, Len(Tiro), C.FireRecoverTime, false, TiroFP);
		break;
	case EFirearmState::Lowering:
		if (Firearm->IsLoaded()) PlaySegment(Erguer, Len(Erguer), 0.f, C.AimOutTime, false, ErguerFP);
		else PlaySegment(Baixar, 0.f, Len(Baixar), C.AimOutTime, false, BaixarFP);
		break;
	case EFirearmState::Reloading:
	{
		const int32 S = FMath::Clamp<int32>(Stage, 0, Firearm->NumStages() - 1);
		const float T0 = Firearm->ReloadTimes[S], T1 = Firearm->ReloadTimes[S + 1];
		PlaySegment(Recarga, T0, T1, (T1 - T0) * Firearm->ReloadScale(), false, RecargaFP);
		break;
	}
	default:
		break;
	}
}

bool AEAWCharacter::UsesHeadCamera() const
{
	// Familias geradas pelo sintetizador (Modelos/animacoes/sintese_golpe.py). As outras ainda usam os bracos antigos.
	// Faca: 1a pessoa pela adaga de 1a pessoa da referencia. Sabre: pela espada longa de 1a pessoa (braco direito) - so
	// quando a 1a pessoa nova do sabre ja foi importada (as antigas foram feitas para a camera dos bracos).
	if (!bFirstPersonActive) return false;
	if (CurrentWeapon == EEAWWeapon::Faca) return true;
	if (CurrentWeapon == EEAWWeapon::Sabre || CurrentWeapon == EEAWWeapon::Machado || CurrentWeapon == EEAWWeapon::Desarmado)
	{
		// sabre e machado: 1a pessoa pela espada de 1a pessoa da referencia (mesma tabela)
		return const_cast<AEAWCharacter*>(this)->CombatAnim(FamilyPrefix() + TEXT("Guarda"), true) != nullptr;
	}
	return false;
}

void AEAWCharacter::UpdateHeadCamera(float Dt)
{
	const int32 HeadIdx = FirstPersonMesh->GetBoneIndex(TEXT("head"));
	if (HeadIdx == INDEX_NONE || !FirstPersonMesh->SkeletalMesh)
	{
		return;
	}
	if (!bHeadRefReady)
	{
		HeadRefCS = FAnimationRuntime::GetComponentSpaceTransformRefPose(FirstPersonMesh->SkeletalMesh->RefSkeleton, HeadIdx);
		FParse::Value(FCommandLine::Get(), TEXT("EAWCamCabeca="), HeadCamAmount);
		bHeadRefReady = true;
	}
	// O pescoco e a cabeca ficam escondidos no corpo de 1a pessoa, e o Unreal congela osso escondido na pose de repouso.
	// Por isso a cabeca e montada aqui: cabeca e pescoco (locais) lidos da animacao que esta tocando + a coluna (visivel).
	FTransform HeadCS = FirstPersonMesh->GetBoneTransform(HeadIdx, FTransform::Identity);
	{
		UAnimSingleNodeInstance* Inst = FirstPersonMesh->GetSingleNodeInstance();
		UAnimSequence* Seq = Inst ? Cast<UAnimSequence>(Inst->GetAnimationAsset()) : nullptr;
		const int32 S3 = FirstPersonMesh->GetBoneIndex(TEXT("spine_03"));
		if (Seq && Seq->GetSkeleton() && S3 != INDEX_NONE)
		{
			const FReferenceSkeleton& RS = Seq->GetSkeleton()->GetReferenceSkeleton();
			auto Local = [&](const TCHAR* Bone, FTransform& Out) -> bool
			{
				const int32 SkelIdx = RS.FindBoneIndex(Bone);
				const TArray<FTrackToSkeletonMap>& Map = Seq->GetCompressedTrackToSkeletonMapTable();
				for (int32 T = 0; T < Map.Num(); ++T)
				{
					if (Map[T].BoneTreeIndex == SkelIdx) { Seq->GetBoneTransform(Out, T, Inst->GetCurrentTime(), false); return true; }
				}
				return false;
			};
			FTransform NeckL, HeadL;
			if (Local(TEXT("neck_01"), NeckL) && Local(TEXT("head"), HeadL))
			{
				HeadCS = HeadL * NeckL * FirstPersonMesh->GetBoneTransform(S3, FTransform::Identity);
			}
		}
	}
	// Olho e direcao do olhar da animacao, no espaco do componente (frente do corpo = +Y do componente).
	const FVector EyeLocal = HeadRefCS.InverseTransformPosition(EyeRestCS);
	const FVector FwdLocal = HeadRefCS.InverseTransformVectorNoScale(FVector(0.f, 1.f, 0.f));
	FVector Eye = HeadCS.TransformPosition(EyeLocal);
	FVector Fwd = HeadCS.TransformVectorNoScale(FwdLocal).GetSafeNormal();
	Eye += Fwd * HeadCamForward;   // camera a frente do olho, como a referencia de 1a pessoa
	// Seguir so parte da cabeca (teste): mistura com o olho e o olhar da pose de repouso.
	Eye = FMath::Lerp(EyeRestCS, Eye, HeadCamAmount);
	Fwd = FMath::Lerp(FVector(0.f, 1.f, 0.f), Fwd, HeadCamAmount).GetSafeNormal();
	// Camera no espaco do componente: olhando para Fwd, sem rolar (o "cima" e o cima do corpo).
	const FMatrix M = FRotationMatrix::MakeFromXZ(Fwd, FVector::UpVector);
	const FTransform CamCS(M.ToQuat(), Eye);
	// Suaviza (tira tremidas da animacao sem atrasar o golpe: ~50 ms).
	if (!bHeadCamStarted)
	{
		HeadCamSmoothed = CamCS; bHeadCamStarted = true;
	}
	else
	{
		const float A = 1.f - FMath::Exp(-Dt * 20.f);
		HeadCamSmoothed.SetLocation(FMath::Lerp(HeadCamSmoothed.GetLocation(), CamCS.GetLocation(), A));
		HeadCamSmoothed.SetRotation(FQuat::Slerp(HeadCamSmoothed.GetRotation(), CamCS.GetRotation(), A));
	}
	static int32 LogCount = 0;
	if (LogCount++ % 120 == 0)
	{
		const int32 S3 = FirstPersonMesh->GetBoneIndex(TEXT("spine_03")), HR = FirstPersonMesh->GetBoneIndex(TEXT("hand_r"));
		UE_LOG(LogEAWCombat, Verbose, TEXT("%s camera-cabeca: cabeca=%s olho=%s olhar=%s coluna3=%s mao_r=%s anim=%s"), *GetName(), *HeadCS.GetLocation().ToCompactString(), *Eye.ToCompactString(), *Fwd.ToCompactString(),
			*FirstPersonMesh->GetBoneTransform(S3, FTransform::Identity).GetLocation().ToCompactString(),
			*FirstPersonMesh->GetBoneTransform(HR, FTransform::Identity).GetLocation().ToCompactString(),
			FirstPersonMesh->GetSingleNodeInstance() && FirstPersonMesh->GetSingleNodeInstance()->GetAnimationAsset() ? *FirstPersonMesh->GetSingleNodeInstance()->GetAnimationAsset()->GetName() : TEXT("?"));
	}
	// Corpo de 1a pessoa em relacao a camera = o inverso da camera no corpo; por cima, o atraso do giro e o passo.
	FirstPersonMesh->SetRelativeTransform(HeadCamSmoothed.Inverse() * FTransform(ViewLag, ViewBob));
}

void AEAWCharacter::UpdateFirearmView(float Dt)
{
	if (!bFirstPersonActive || !IsLocallyControlled() || GetMesh()->IsSimulatingPhysics() || Dt <= 0.f)
	{
		return;
	}
	const EFirearmState S = Firearm->GetState();
	const bool bUp = UsingMusketFire() && Wounds->CanFight()
		&& (S == EFirearmState::Raising || S == EFirearmState::Aiming || S == EFirearmState::Firing);
	const FFirearmConfig& C = Firearm->Config;
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, bUp ? 1.f : 0.f, Dt, 1.f / (bUp ? C.AimInTime : C.AimOutTime));
	const float A = AimAlpha * AimAlpha * (3.f - 2.f * AimAlpha);
	const float Free = 1.f - 0.85f * A;   // mirando, quase sem balanco do passo/atraso (o balanco da mira e outro)

	// --- Arma com inercia: atrasa o giro da camera (Chivalry: ~1-2 graus a 100 graus/s, ~70 ms) ---
	const FRotator Ctrl = GetControlRotation();
	const FRotator dR = (Ctrl - PrevControlRot).GetNormalized();
	PrevControlRot = Ctrl;
	const float YawRate = dR.Yaw / Dt, PitchRate = dR.Pitch / Dt;
	const FRotator LagTarget(FMath::Clamp(-PitchRate * 0.012f, -3.f, 3.f), FMath::Clamp(-YawRate * 0.014f, -4.f, 4.f),
		FMath::Clamp(-YawRate * 0.008f, -3.f, 3.f));
	ViewLag = FMath::RInterpTo(ViewLag, LagTarget * Free, Dt, 9.f);

	// --- Passo: balanco da arma e da camera (andar ~1,5 Hz, trote ~2,2 Hz, correr ~3 Hz), inclina de lado ---
	const FVector LocalVel = GetActorTransform().InverseTransformVectorNoScale(GetVelocity());
	const float Speed = GetCharacterMovement()->IsMovingOnGround() ? GetVelocity().Size2D() : 0.f;
	const float Amp = FMath::Clamp(Speed / 300.f, 0.f, 1.4f);
	BobPhase = FMath::Fmod(BobPhase + Dt * 2.f * PI * (1.f + Speed / 250.f), 2.f * PI);
	ViewBob = FVector(0.f, 0.9f * Amp * FMath::Sin(BobPhase), -0.6f * Amp * FMath::Abs(FMath::Sin(BobPhase))) * Free;
	const FVector CamRight = FRotationMatrix(FRotator(0.f, Ctrl.Yaw, 0.f)).GetUnitAxis(EAxis::Y);
	StrafeRoll = FMath::FInterpTo(StrafeRoll, FMath::Clamp(FVector::DotProduct(GetVelocity(), CamRight) / 300.f, -1.f, 1.f) * 1.5f, Dt, 6.f);
	CamBob = FRotator(0.5f * Amp * FMath::Sin(2.f * BobPhase), 0.f, 0.35f * Amp * FMath::Sin(BobPhase) + StrafeRoll) * (1.f - 0.6f * A);

	// --- Aterrissagem: a camera afunda e volta (mola) ---
	LandDipVel += (-LandDip * 120.f - LandDipVel * 18.f) * Dt;
	LandDip += LandDipVel * Dt;

	// Rosto na coronha: a camera vai ao olho direito; o foco fecha o campo de visao.
	Camera->SetRelativeLocation(AimEyeOffset * A + FVector(0.f, 0.f, LandDip));
	static const bool bFovCmd = FParse::Value(FCommandLine::Get(), TEXT("EAWFovCorpo="), MeleeFieldOfView);
	const float BaseFov = UsesHeadCamera() ? MeleeFieldOfView : FPFieldOfView;
	Camera->SetFieldOfView(FMath::Lerp(BaseFov, AimFieldOfView, A));

	// Balanco: respiracao + cansaco do braco (cresce segurando a mira) + andar.
	AimHoldTime = (S == EFirearmState::Aiming) ? AimHoldTime + Dt : 0.f;
	const float T = GetWorld()->GetTimeSeconds();
	const float Moving = FMath::Min(1.f, GetVelocity().Size2D() / WalkSpeed);
	const float SwayAmp = (0.35f + FMath::Min(1.2f, 0.08f * AimHoldTime) + 0.8f * Moving) * A;
	SwayRot = FRotator(
		SwayAmp * (0.7f * FMath::PerlinNoise1D(T * 0.55f + 20.f) + 0.3f * FMath::Sin(2.f * PI * 0.25f * T)),
		SwayAmp * FMath::PerlinNoise1D(T * 0.45f), 0.f);
	// Os bracos e a arma giram em volta do olho (a linha do cano continua passando pelo olho);
	// por cima, o atraso do giro e o balanco do passo.
	const FVector Eye = AimEyeOffset * A;
	SwitchDip = FMath::Max(0.f, SwitchDip - Dt / 0.4f);
	const float Dip = FMath::Sin(SwitchDip * PI * 0.5f);   // cai rapido, sobe suave
	FirstPersonMesh->SetRelativeTransform(FPBase * FTransform(ViewLag + FRotator(-25.f * Dip, 0.f, 0.f), ViewBob + FVector(0.f, 0.f, -35.f * Dip))
		* FTransform(-Eye) * FTransform(SwayRot) * FTransform(Eye));
	if (UsesHeadCamera())
	{
		UpdateHeadCamera(Dt);   // corpo a corpo com animacoes do sintetizador: a camera e a cabeca da animacao
	}
	else
	{
		bHeadCamStarted = false;
	}

	// Coice: a camera sobe em ~0,1 s.
	if (!RecoilPending.IsNearlyZero(0.01f) && Controller)
	{
		const FRotator Step = RecoilPending * FMath::Min(1.f, Dt * 25.f);
		Controller->SetControlRotation(Controller->GetControlRotation() + Step);
		RecoilPending -= Step;
	}
}

void AEAWCharacter::GetShotAim(FVector& Origin, FVector& Dir)
{
	Origin = Camera->GetComponentLocation();
	if (FParse::Param(FCommandLine::Get(), TEXT("EAWDiagBala")))
	{
		const FTransform Cam = Camera->GetComponentTransform();
		auto L = [&](FName B) { return Cam.InverseTransformPosition(FirstPersonMesh->GetSocketLocation(B)).ToString(); };
		UE_LOG(LogEAWCombat, Log, TEXT("diag mira (espaco da camera): hand_r=%s weapon_r=%s weapon_r_tip=%s pistola_boca=%s"), *L(TEXT("hand_r")), *L(TEXT("weapon_r")), *L(TEXT("weapon_r_tip")), *L(TEXT("pistola_boca")));
	}
	const FFirearmConfig& C = Firearm->Config;
	// Desvio do cano liso (normal, desvio padrao em graus); sem mirar, o tiro sai muito mais aberto.
	// Bot: desvio do cano + erro de mira de uma pessoa (0,25 grau): a 25 m, ~metade dos tiros acerta o corpo.
	const float Sigma = !IsPlayerControlled() ? C.AimSpreadDeg + 0.25f : AimAlpha > 0.9f ? C.AimSpreadDeg : 3.f;
	auto Gauss = []()
	{
		const float U1 = FMath::Max(1e-6f, FMath::FRand()), U2 = FMath::FRand();
		return FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2);
	};
	const FRotator Local = SwayRot + FRotator(Sigma * Gauss(), Sigma * Gauss(), 0.f);
	Dir = AimRoot->GetComponentRotation().RotateVector(Local.Vector());
}

void AEAWCharacter::PlayShotEffects(const FVector& Dir)
{
	USkeletalMeshComponent* Src = (bFirstPersonActive && IsLocallyControlled()) ? FirstPersonMesh : GetMesh();
	const bool bP = CurrentWeapon == EEAWWeapon::Pistola;
	const FVector Muzzle = Src->GetSocketLocation(bP ? TEXT("pistola_boca") : TEXT("arma_boca"));
	const FVector Pan = Src->GetSocketLocation(bP ? TEXT("weapon_r") : TEXT("arma_cao"));
	AEAWSmokeFX::MuzzleBlast(GetWorld(), Muzzle, Dir, Pan);
	if (IsLocallyControlled())
	{
		const FFirearmConfig& C = Firearm->Config;
		RecoilPending += FRotator(C.RecoilPitch, FMath::FRandRange(-C.RecoilYaw, C.RecoilYaw), 0.f);
		AddTrauma(0.55f);
	}
}

void AEAWCharacter::AddWoundMark(const FVector& Location, const FVector& Dir, FName Bone, uint8 Shape)
{
	// Marca de ferimento (Blood Impact Effect, 2026-11-30): fica no corpo, presa ao osso (acompanha a animacao e o ragdoll).
	// Shape 0 = furo de bala (2,6 cm); 1 = talho de corte (8 x 1,6 cm, deitado); 2 = estocada (furo largo); 3 = talho em pe (golpe de cima).
	// Em volta, a farda empapada de sangue, comprida para baixo (o sangue que escorreu).
	static UMaterialInterface* WoundMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Efeitos/M_Ferida.M_Ferida"));
	if (!CapMesh || WoundMarks >= 12 || !AEAWBloodFX::IsGoreEnabled() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Bone == NAME_None)
	{
		Bone = GetMesh()->FindClosestBone(Location);
	}
	if (Bone == NAME_None || HiddenBones.Contains(Bone))
	{
		return;
	}
	const FVector D = Dir.GetSafeNormal();
	UStaticMeshComponent* W = NewObject<UStaticMeshComponent>(this);
	W->SetStaticMesh(CapMesh);
	if (WoundMat)
	{
		W->SetMaterial(0, WoundMat);
	}
	W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	W->SetCastShadow(false);
	W->RegisterComponent();
	// O eixo X do disco fica deitado no sentido do talho (horizontal, perpendicular ao golpe).
	FVector Along = FVector::CrossProduct(FVector::UpVector, D).GetSafeNormal();
	if (Shape == 3)
	{
		Along = (FVector::UpVector - D * FVector::DotProduct(FVector::UpVector, D)).GetSafeNormal();   // golpe de cima: talho em pe
	}
	const FRotator Rot = Along.IsNearlyZero() ? FRotationMatrix::MakeFromZ(-D).Rotator() : FRotationMatrix::MakeFromZX(-D, Along).Rotator();
	const FVector Scale = (Shape == 1 || Shape == 3) ? FVector(0.08f, 0.016f, 0.008f) : Shape == 2 ? FVector(0.038f, 0.03f, 0.01f) : FVector(0.026f, 0.026f, 0.008f);
	W->SetWorldTransform(FTransform(Rot, Location - D * 0.4f, Scale));
	W->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepWorldTransform, Bone);
	GoreComponents.Add(W);
	++WoundMarks;
	if (UDecalComponent* Stain = AEAWBloodFX::BodyStain(GetMesh(), Bone, Location, D, (Shape == 1 || Shape == 3) ? 6.f : 4.5f))
	{
		GoreDecals.Add(Stain);
	}
}

void AEAWCharacter::ReceiveBullet(const FVector& Location, const FVector& Dir, FName Bone, float EnergyJ, EBodyRegion Region, uint8 Gore)
{
	const FVector D = Dir.GetSafeNormal();
	if (Bone == NAME_None)
	{
		Bone = GetMesh()->FindClosestBone(Location);
	}
	AddWoundMark(Location, D, Bone, 0);   // ferida de entrada
	// o ponto do ferimento vale mesmo se este aviso chegar antes do estado (o fio de sangue sai dele na queda)
	LastHitLocation = Location;
	LastHitRegion = Region;
	LastHitTime = GetWorld()->GetTimeSeconds();
	bLastHitBlunt = false;
	// Respingo de volta na entrada; com energia alta a bala atravessa e espirra do outro lado.
	AEAWBloodFX::Burst(GetWorld(), Location, -D + FVector(0.f, 0.f, 0.3f), 10, 160.f, this);
	if (EnergyJ > 600.f)
	{
		AEAWBloodFX::Burst(GetWorld(), Location + D * 25.f, D + FVector(0.f, 0.f, 0.1f), 22, 380.f, this);
	}
	LastHitDir = D.GetSafeNormal2D();
	if (Gore == Gore_ShatterHead)
	{
		// decidido pelo servidor (mosquete na cabeca; pistola a queima-roupa): a cabeca esfacela
		ApplyGore(Gore_ShatterHead, TEXT("head"), Location, D, 600.f + EnergyJ * 0.5f);
		return;
	}
	if (Wounds->CanFight())
	{
		ReactToHit(LastHitDir, false, FMath::Clamp(EnergyJ / 2400.f, 0.4f, 1.f));
	}
	else
	{
		// Queda: braco/perna arrancado so com tiro muito forte e de perto (mais de 1800 J).
		const bool bSever = EnergyJ > 1800.f && (Region == EBodyRegion::Arms || Region == EBodyRegion::Legs);
		NoteHit(Region, Location, D, bSever);
		if (GetMesh()->IsSimulatingPhysics())
		{
			// Quantidade de movimento da bala (exagerada 3x para se ver no corpo).
			const float SpeedMs = FMath::Sqrt(2.f * EnergyJ / FMath::Max(0.001f, Firearm->Config.BallMassKg));
			GetMesh()->AddImpulseAtLocation(D * Firearm->Config.BallMassKg * SpeedMs * 100.f * 3.f, Location, Bone);
		}
	}
}

// ---------------------------------------------------------------------------
// Giro do corpo: a camera gira na hora; o corpo acompanha com velocidade propria.
// Parado e sem lutar, os pes so viram quando a mira passa de TurnInPlaceAngle (o tronco torce ate la,
// ver EAWAnimInstance); andando, lutando ou mirando, o corpo segue a mira a 540 graus/s.
// ---------------------------------------------------------------------------

void AEAWCharacter::UpdateBodyTurn(float Dt)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || !Controller || !Wounds->CanFight())
	{
		if (Move) Move->bUseControllerDesiredRotation = false;
		return;
	}
	const float Delta = FRotator::NormalizeAxis(GetControlRotation().Yaw - GetActorRotation().Yaw);
	const bool bMoving = GetVelocity().Size2D() > 20.f;
	const bool bBusy = Combat->GetState() != EMeleeState::Idle
		|| (IsFirearmWeapon(CurrentWeapon) && Firearm->GetState() != EFirearmState::Lowered && Firearm->GetState() != EFirearmState::Reloading);
	if (!bMoving && !bBusy)
	{
		if (FMath::Abs(Delta) > TurnInPlaceAngle) bTurnInPlace = true;
		else if (FMath::Abs(Delta) < 4.f) bTurnInPlace = false;
	}
	else
	{
		bTurnInPlace = false;
	}
	const bool bFollow = bMoving || bBusy || bTurnInPlace;
	Move->bUseControllerDesiredRotation = bFollow;
	// Virar no lugar e mais calmo (passinhos); andando/lutando, rapido. O giro acelera e freia (antes comecava ja em
	// 320-540 graus/s: o tronco, que vinha torcendo, invertia num quadro - o maior "pulo" medido no roteiro de movimento).
	const float MaxRate = bTurnInPlace ? 320.f : 540.f;
	const float Brake = FMath::Sqrt(2.f * TurnAccel * FMath::Abs(Delta));   // freia a tempo de parar no alvo
	TurnRateNow = bFollow ? FMath::Min3(TurnRateNow + TurnAccel * Dt, MaxRate, FMath::Max(40.f, Brake)) : 0.f;
	Move->RotationRate = FRotator(0.f, TurnRateNow, 0.f);
}

void AEAWCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// Aterrissagem pesada: camera afunda proporcional a velocidade de queda (mola em UpdateFirearmView).
	const float Fall = -GetCharacterMovement()->Velocity.Z;
	LandDipVel -= FMath::Clamp(Fall * 0.12f, 0.f, 90.f);
	AddTrauma(FMath::Clamp((Fall - 300.f) / 900.f, 0.f, 0.5f));
}

// ---------------------------------------------------------------------------
// Configuracao de combate de cada arma (valores iniciais de teste; ajustar jogando)
// ---------------------------------------------------------------------------

void AEAWCharacter::ApplyWeaponCombatConfig()
{
	FMeleeWeaponConfig C;   // comeca com os valores do sabre
	auto Scale = [&C](EAttackDirection Dir, float Time, float Damage, float Stamina)
	{
		if (FMeleeAttackSpec* S = C.Attacks.Find(Dir))
		{
			S->Windup *= Time; S->ComboWindup *= Time; S->RiposteWindup *= Time; S->Release *= Time; S->Recovery *= Time;
			S->BaseDamage = Damage; S->StaminaCost = Stamina;
		}
	};
	Combat->GripSocket = TEXT("weapon_r");
	Combat->TipSocket = TEXT("weapon_r_tip");
	Combat->AnimBladeStart = 7.5f;
	Combat->AnimBladeLength = 0.f;
	switch (CurrentWeapon)
	{
	case EEAWWeapon::Faca:
		// Faca: rapida, curta (20 cm), fere menos no corte e muito na estocada.
		C.WeaponName = TEXT("Faca");
		Scale(EAttackDirection::SlashLeft, 0.7f, 28.f, 7.f);
		Scale(EAttackDirection::SlashRight, 0.7f, 28.f, 7.f);
		Scale(EAttackDirection::Overhead, 0.75f, 32.f, 8.f);
		Scale(EAttackDirection::Stab, 0.7f, 48.f, 7.f);
		Scale(EAttackDirection::Special, 0.85f, 150.f, 22.f);
		C.ParryWindow = 0.26f;
		Combat->AnimBladeStart = 2.f;
		Combat->AnimBladeLength = 20.f;
		break;
	case EEAWWeapon::Machado:
		// Machado de sapador: lento e pesado; o que corta e a cabeca (ultimos 16 cm do cabo de 70 cm).
		C.WeaponName = TEXT("Machado");
		Scale(EAttackDirection::SlashLeft, 1.2f, 55.f, 14.f);
		Scale(EAttackDirection::SlashRight, 1.2f, 55.f, 14.f);
		Scale(EAttackDirection::Overhead, 1.2f, 72.f, 16.f);
		Scale(EAttackDirection::Stab, 1.1f, 30.f, 10.f);
		Scale(EAttackDirection::Special, 1.1f, 150.f, 28.f);
		C.StunWhenParried = 0.7f;
		Combat->AnimBladeStart = 46.f;
		Combat->AnimBladeLength = 18.f;
		break;
	case EEAWWeapon::Desarmado:
		// Punhos: rapidos e fracos; o que acerta e o antebraco e o punho (o lado muda por golpe, ver HandleCombatState).
		C.WeaponName = TEXT("Desarmado");
		Scale(EAttackDirection::SlashLeft, 0.75f, 10.f, 6.f);    // jab
		Scale(EAttackDirection::SlashRight, 0.8f, 13.f, 7.f);    // direto
		Scale(EAttackDirection::Overhead, 0.9f, 16.f, 9.f);      // soco de cima
		Scale(EAttackDirection::Stab, 0.85f, 14.f, 8.f);         // gancho
		Scale(EAttackDirection::Sprint, 0.9f, 16.f, 10.f);
		Scale(EAttackDirection::Jump, 0.9f, 16.f, 10.f);
		C.Attacks.Remove(EAttackDirection::Special);              // sem golpe especial
		C.BladeRadius = 6.f;
		C.ParryWindow = 0.28f;
		Combat->GripSocket = TEXT("lowerarm_r");
		Combat->TipSocket = TEXT("hand_r");
		Combat->AnimBladeStart = 16.f;
		Combat->AnimBladeLength = 20.f;
		break;
	case EEAWWeapon::Mosquete:
		// Mosquete com baioneta (tecla X): coronhada atordoa, estocadas tem alcance de ~1,9 e ~2,1 m.
		C.WeaponName = TEXT("Mosquete");
		Scale(EAttackDirection::SlashLeft, 1.05f, 55.f, 12.f);    // estocada da cintura (botao esquerdo, como no video x1)
		Scale(EAttackDirection::SlashRight, 1.05f, 55.f, 12.f);
		Scale(EAttackDirection::Overhead, 1.25f, 62.f, 18.f);     // estocada longa (E)
		Scale(EAttackDirection::Stab, 1.25f, 38.f, 14.f);         // coronhada (C)
		Scale(EAttackDirection::Special, 1.1f, 160.f, 28.f);      // estocada especial (Fig. 9: investida com a baioneta)
		C.StunWhenParried = 0.65f;
		C.ParryWindow = 0.32f;
		Combat->GripSocket = TEXT("arma_boca");
		Combat->TipSocket = TEXT("arma_ponta");
		Combat->AnimBladeStart = 0.f;
		break;
	default:
		break;
	}
	Combat->DefaultConfig = C;
	SavedGrip = Combat->GripSocket; SavedTip = Combat->TipSocket;
	SavedBladeStart = Combat->AnimBladeStart; SavedBladeLength = Combat->AnimBladeLength;
}

// ---------------------------------------------------------------------------
// Pegar arma do chao: olhar para ela perto (ate 2,2 m), segurar F por 3 s. A nova ocupa a vaga
// do mesmo tipo (fogo ou corpo a corpo) e a antiga cai no chao.
// ---------------------------------------------------------------------------

static const float PickupRange = 220.f;
static const float PickupTime = 3.f;

void AEAWCharacter::UpdatePickup(float Dt)
{
	if (!IsLocallyControlled() || !IsPlayerControlled() || !Wounds->CanFight())
	{
		PickupTarget = nullptr;
		bPickupHeld = false;
		return;
	}
	// A arma no chao mais perto do centro da visao.
	const FVector Eye = Camera->GetComponentLocation();
	const FVector View = Camera->GetForwardVector();
	AEAWDroppedWeapon* Best = nullptr;
	float BestScore = -1.f;
	for (TActorIterator<AEAWDroppedWeapon> It(GetWorld()); It; ++It)
	{
		const FVector To = It->GetActorLocation() - Eye;
		const float Dist = To.Size();
		if (Dist > PickupRange)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(To / FMath::Max(1.f, Dist), View);
		if (Dot < 0.55f && Dist > 110.f)
		{
			continue;
		}
		const float Score = Dot - Dist / 1000.f;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = *It;
		}
	}
	PickupTarget = Best;
	if (bPickupHeld)
	{
		if (!PickupHeldTarget.IsValid() || PickupHeldTarget.Get() != Best)
		{
			InputInteractReleased();   // saiu de perto ou olhou para outra: cancela
			return;
		}
		PickupProgress = FMath::Min(1.f, PickupProgress + Dt / PickupTime);
	}
}

void AEAWCharacter::InputInteractPressed()
{
	if (!PickupTarget.IsValid() || !Wounds->CanFight())
	{
		return;
	}
	bPickupHeld = true;
	PickupProgress = 0.f;
	PickupHeldTarget = PickupTarget;
	ServerStartPickup(PickupTarget.Get());
}

void AEAWCharacter::InputInteractReleased()
{
	if (bPickupHeld)
	{
		bPickupHeld = false;
		PickupProgress = 0.f;
		PickupHeldTarget = nullptr;
		ServerCancelPickup();
	}
}

void AEAWCharacter::ServerStartPickup_Implementation(AEAWDroppedWeapon* Target)
{
	if (!Target || FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > PickupRange + 120.f)
	{
		return;
	}
	ServerPickupTarget = Target;
	GetWorldTimerManager().SetTimer(PickupTimer, this, &AEAWCharacter::CompletePickup, PickupTime, false);
}

void AEAWCharacter::ServerCancelPickup_Implementation()
{
	ServerPickupTarget = nullptr;
	GetWorldTimerManager().ClearTimer(PickupTimer);
}

void AEAWCharacter::CompletePickup()
{
	AEAWDroppedWeapon* Target = ServerPickupTarget.Get();
	ServerPickupTarget = nullptr;
	if (!Target || !Wounds->CanFight() || FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > PickupRange + 120.f)
	{
		return;
	}
	const EEAWWeapon New = Target->GetWeapon();
	const bool bNewLoaded = Target->IsLoaded();
	const EEAWWeapon Old = IsFirearmWeapon(New) ? PrimaryWeapon : SecondaryWeapon;
	// A antiga cai no chao (o mosquete leva junto se estava carregado).
	const bool bOldLoaded = !IsFirearmWeapon(Old) || Firearm->IsLoaded();
	Target->Destroy();
	DropWeapon(Old, bOldLoaded, GetActorForwardVector() * 80.f);
	EquipWeapon(New);
	if (IsFirearmWeapon(New))
	{
		Firearm->SetLoaded(bNewLoaded);
	}
	UE_LOG(LogEAWCombat, Log, TEXT("%s pegou %s e largou %s"), *GetName(), *AEAWDroppedWeapon::WeaponName(New).ToString(),
		*AEAWDroppedWeapon::WeaponName(Old).ToString());
}

void AEAWCharacter::DropWeapon(EEAWWeapon W, bool bLoaded, const FVector& ExtraVelocity)
{
	if (!HasAuthority())
	{
		return;
	}
	// Sai da mao, na posicao do osso da arma (o mosquete pelo osso proprio; as outras pela mao).
	const FName Bone = W != CurrentWeapon ? FName(TEXT("weapon_r")) : W == EEAWWeapon::Mosquete ? FName(TEXT("arma")) : W == EEAWWeapon::Pistola ? FName(TEXT("pistola")) : FName(TEXT("weapon_r"));
	FTransform At = GetMesh()->GetSocketTransform(Bone);
	At.SetScale3D(FVector::OneVector);
	AEAWDroppedWeapon::Drop(GetWorld(), W, At, GetVelocity() + ExtraVelocity + FVector(0.f, 0.f, 60.f), bLoaded);
}

// ---------------------------------------------------------------------------
// Tiro de cada arma de fogo: mosquete Charleville 1777 e pistola de cavalaria An IX
// ---------------------------------------------------------------------------

void AEAWCharacter::ApplyFirearmConfig()
{
	if (!IsFirearmWeapon(CurrentWeapon))
	{
		return;
	}
	FFirearmConfig C;   // valores do mosquete
	if (CurrentWeapon == EEAWWeapon::Pistola)
	{
		// An IX: cano de 20 cm, carga menor -> ~220 m/s; bala de 22 g / 16,5 mm; cano curto = menos preciso.
		C.MuzzleVelocity = 22000.f;
		C.BallMassKg = 0.022f;
		C.BallDiameterCm = 1.65f;
		C.AimSpreadDeg = 0.9f;
		C.AimInTime = 0.40f;
		C.AimOutTime = 0.35f;
		C.FireRecoverTime = 0.60f;
		C.ReloadTime = 11.f;
		C.RecoilPitch = 9.f;
		C.RecoilYaw = 2.f;
		C.AimMoveSpeedMult = 0.75f;
		C.ReloadMoveSpeedMult = 0.6f;
		C.AimTurnCap = 170.f;
		// Etapas (quadros 1, 112, 162, 224, 256, 270 da AS_Pistola_Recarga): escorva, polvora e bala, socar, vareta e cao, guarda.
		Firearm->ReloadTimes = { 0.f, 111.f / 30.f, 161.f / 30.f, 223.f / 30.f, 255.f / 30.f, 269.f / 30.f };
		// Mira de braco esticado: a camera vai ao olho direito (medido no Blender: 5,7 cm a frente, 1,9 a direita, 2,7 acima).
		AimEyeOffset = FVector(5.7f, 1.9f, 2.7f);
	}
	else
	{
		Firearm->ReloadTimes = { 0.f, 139.f / 30.f, 209.f / 30.f, 295.f / 30.f, 365.f / 30.f, 443.f / 30.f, 479.f / 30.f };
		AimEyeOffset = FVector(9.4f, 5.6f, 4.5f);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("EAWRecargaRapida")))
	{
		C.ReloadTime = 3.f;
	}
	Firearm->Config = C;
}

void AEAWCharacter::VitrinePose(UAnimSequence* Anim, float Time, const FString& Familia)
{
	const EEAWWeapon W = Familia == TEXT("Faca") ? EEAWWeapon::Faca : Familia == TEXT("Machado") ? EEAWWeapon::Machado
		: Familia == TEXT("Mosquete") ? EEAWWeapon::Mosquete : Familia == TEXT("Desarmado") ? EEAWWeapon::Desarmado : EEAWWeapon::Sabre;
	if (W != CurrentWeapon)
	{
		EquipWeapon(W);
	}
	if (!Anim)
	{
		return;
	}
	if (UEAWAnimInstance* VitLayers = Cast<UEAWAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		VitLayers->SetCombatSegment(Anim, Time, Time + 0.001f, 1000.f, false, true);   // parada e de corpo inteiro
	}
	else
	{
		GetMesh()->PlayAnimation(Anim, false);
		GetMesh()->SetPosition(Time, false);
		GetMesh()->SetPlayRate(0.f);
	}
}
