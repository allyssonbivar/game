#include "EAWGameMode.h"
#include "EAWCharacter.h"
#include "EAWBotController.h"
#include "EAWHUD.h"
#include "Weapons/EAWFirearmComponent.h"
#include "Weapons/EAWDroppedWeapon.h"
#include "Weapons/EAWCannonBall.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Combat/MeleeCombatComponent.h"
#include "EmpiresAtWar.h"
#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Tools/EAWBench.h"
#include "LandscapeProxy.h"
#include "AssetRegistryModule.h"
#include "Animation/AnimSequence.h"

AEAWGameMode::AEAWGameMode()
{
	DefaultPawnClass = AEAWCharacter::StaticClass();
	HUDClass = AEAWHUD::StaticClass();
}

void AEAWGameMode::SpawnTestField(UWorld* World)
{
	if (!World)
	{
		return;
	}
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("EAWCampo")))
		{
			return;   // ja existe nesta maquina
		}
	}
	// Mesmo lugar em todas as maquinas: embaixo do primeiro PlayerStart do mapa.
	FVector From = FVector::ZeroVector;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		From = It->GetActorLocation();
		break;
	}
	FHitResult Hit;
	const float FloorZ = World->LineTraceSingleByChannel(Hit, From, From - FVector(0.f, 0.f, 1000.f), ECC_Visibility) ? Hit.ImpactPoint.Z : From.Z - 100.f;
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AStaticMeshActor* Field = World->SpawnActor<AStaticMeshActor>(FVector(From.X, From.Y, FloorZ - 0.5f), FRotator::ZeroRotator, P))
	{
		Field->Tags.Add(TEXT("EAWCampo"));
		Field->SetMobility(EComponentMobility::Movable);
		Field->GetStaticMeshComponent()->SetStaticMesh(Plane);
		Field->SetActorScale3D(FVector(600.f, 600.f, 1.f));
		Field->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	}
}

APawn* AEAWGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	// Multiplayer: cada jogador nasce 2,5 m ao lado do anterior (o mapa de teste tem um so PlayerStart).
	FTransform T = SpawnTransform;
	const int32 N = SpawnCount++;
	const float Side = (N % 2 == 0 ? 1.f : -1.f) * 250.f * ((N + 1) / 2);
	T.AddToTranslation(T.GetRotation().GetRightVector() * Side);
	// Nacao definida antes do BeginPlay (spawn adiado): jogadores alternam Franca/Gra-Bretanha pela ordem de entrada.
	APawn* Pawn = GetWorld()->SpawnActorDeferred<APawn>(GetDefaultPawnClassForController(NewPlayer), T, nullptr, GetInstigator(),
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (AEAWCharacter* Soldier = Cast<AEAWCharacter>(Pawn))
	{
		Soldier->Nacao = NacaoDoJogador(N);
	}
	if (Pawn)
	{
		Pawn->FinishSpawning(T);
	}
	return Pawn;
}

uint8 AEAWGameMode::NacaoDoJogador(int32 Indice) const
{
	// -EAWNacao=FR|GB : nacao do 1o jogador (padrao Franca); os seguintes alternam.
	FString Nome;
	const uint8 Base = FParse::Value(FCommandLine::Get(), TEXT("EAWNacao="), Nome) ? AEAWCharacter::NacaoPorNome(Nome, 0) : 0;
	return (Indice % 2 == 0) ? Base : 1 - Base;
}

uint8 AEAWGameMode::NacaoDoBot() const
{
	// -EAWNacaoBot=FR|GB ; sem ele, o bot e do lado oposto ao 1o jogador.
	FString Nome;
	if (FParse::Value(FCommandLine::Get(), TEXT("EAWNacaoBot="), Nome))
	{
		return AEAWCharacter::NacaoPorNome(Nome, 1);
	}
	return 1 - NacaoDoJogador(0);
}

AEAWCharacter* AEAWGameMode::SpawnSoldier(const FVector& Loc, const FRotator& Rot, uint8 Nacao)
{
	const FTransform T(Rot, Loc);
	AEAWCharacter* S = GetWorld()->SpawnActorDeferred<AEAWCharacter>(AEAWCharacter::StaticClass(), T, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (S)
	{
		S->Nacao = Nacao;
		S->FinishSpawning(T);
	}
	return S;
}

void AEAWGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	const TCHAR* Cmd = FCommandLine::Get();
	const bool bDuel = FParse::Param(Cmd, TEXT("EAWDuelo"));

	// -EAWCampo: chao de 600 x 600 m (o mapa de teste termina a ~5 m). Criado em cada maquina (servidor e clientes).
	if (FParse::Param(Cmd, TEXT("EAWCampo")))
	{
		SpawnTestField(GetWorld());
	}
	// -EAWBench=0,0.25,0.5,1: mede o peso da grama em cada densidade e fecha (Tools/EAWBench).
	if (FCString::Strifind(Cmd, TEXT("-EAWBench")) && !TActorIterator<AEAWBench>(GetWorld()))
	{
		GetWorld()->SpawnActor<AEAWBench>();
	}

	FString Vitrine;
	if (FParse::Value(Cmd, TEXT("EAWVitrine="), Vitrine, false))
	{
		SetupVitrine(NewPlayer, Vitrine);   // sem pawn para o jogador
		return;
	}
	if (bDuel)
	{
		SetupDuel(NewPlayer);   // sem pawn para o jogador
	}
	else
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
		if ((bSpawnBotOnStart || FParse::Param(Cmd, TEXT("EAWBot"))) && !bSpawnedInitialBot && NewPlayer && NewPlayer->GetPawn())
		{
			bSpawnedInitialBot = true;
			AEAWCharacter* Bot = SpawnBotNear(NewPlayer->GetPawn());
			// -EAWCamBot=N : camera fixa a N cm ao lado do bot, na altura do pescoco (ver sangue e fumaca de perto).
			float CamDist = 0.f;
			if (Bot && FParse::Value(Cmd, TEXT("EAWCamBot="), CamDist))
			{
				const FVector Neck = Bot->GetActorLocation() + FVector(0.f, 0.f, 55.f);
				const FVector Shooter = NewPlayer->GetPawn()->GetActorLocation();
				const FVector Side = FVector::CrossProduct((Neck - Shooter).GetSafeNormal2D(), FVector::UpVector);
				// -EAWCamAlto=N : sobe a camera N cm e olha para o chao do bot (ver a poca de sangue).
				float CamUp = 0.f;
				FParse::Value(Cmd, TEXT("EAWCamAlto="), CamUp);
				// -EAWCamNoBot : a camera fica ao lado do proprio bot (nao no meio do caminho: sem a fumaca do tiro na frente)
				const bool bCamNoBot = FParse::Param(Cmd, TEXT("EAWCamNoBot"));
				const FVector CamLoc = (bCamNoBot ? Neck : (Neck + Shooter) * 0.5f) + Side * CamDist + FVector(0.f, 0.f, -10.f + CamUp);
				// -EAWCamJogador : olha para o seu soldado (ver agachar, andar agachado, recarga e fumaca em 3a pessoa).
				const FVector LookAt = FParse::Param(Cmd, TEXT("EAWCamJogador")) ? Shooter - FVector(0.f, 0.f, 25.f)
					: bCamNoBot ? Bot->GetActorLocation() - FVector(0.f, 0.f, 45.f + CamUp * 0.5f)
					: CamUp > 0.f ? Bot->GetActorLocation() - FVector(0.f, 0.f, 80.f) : Neck * 0.7f + Shooter * 0.3f;
				if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (LookAt - CamLoc).Rotation()))
				{
					Cam->GetCameraComponent()->SetFieldOfView(70.f);
					NewPlayer->SetViewTarget(Cam);
				}
			}
		}
	}

	if (FParse::Param(Cmd, TEXT("EAWAutoAtaque")) && NewPlayer && !AutoPC.IsValid())
	{
		AutoPC = NewPlayer;
		GetWorldTimerManager().SetTimer(AutoTimer, this, &AEAWGameMode::AutoAttack, 1.8f, true, 0.6f);
	}
	if (FParse::Param(Cmd, TEXT("EAWAutoEspecial")) && NewPlayer && !AutoPC.IsValid())
	{
		AutoPC = NewPlayer;
		GetWorldTimerManager().SetTimer(AutoTimer, this, &AEAWGameMode::AutoSpecial, 0.1f, true, 1.0f);
	}

	// -EAWArmasNoChao: faca e machado no chao a frente do jogador; -EAWAutoPegar: segura F sozinho depois de 1,5 s.
	if (FParse::Param(Cmd, TEXT("EAWArmasNoChao")) && NewPlayer && NewPlayer->GetPawn())
	{
		const APawn* P = NewPlayer->GetPawn();
		const FVector F = P->GetActorForwardVector(), R = P->GetActorRightVector(), Base = P->GetActorLocation() - FVector(0.f, 0.f, 60.f);
		AEAWDroppedWeapon::Drop(GetWorld(), EEAWWeapon::Faca, FTransform(FRotator(0.f, 30.f, 0.f), Base + F * 120.f - R * 10.f), FVector::ZeroVector, true);
		AEAWDroppedWeapon::Drop(GetWorld(), EEAWWeapon::Machado, FTransform(FRotator(0.f, 80.f, 0.f), Base + F * 160.f + R * 120.f), FVector::ZeroVector, true);
		AEAWDroppedWeapon::Drop(GetWorld(), EEAWWeapon::Pistola, FTransform(FRotator(0.f, -40.f, 0.f), Base + F * 150.f - R * 120.f), FVector::ZeroVector, true);
		if (FParse::Param(Cmd, TEXT("EAWAutoPegar")))
		{
			TWeakObjectPtr<AEAWCharacter> Soldier = Cast<AEAWCharacter>(NewPlayer->GetPawn());
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Soldier]()
			{
				if (Soldier.IsValid()) Soldier->TestStartPickup();
			}), 1.5f, false);
		}
	}

	if (FCString::Strifind(Cmd, TEXT("EAWTesteCanhao=")) && !GetWorldTimerManager().IsTimerActive(CannonTimer))
	{
		// um tiro a cada 6 s (com "Todos" troca o alvo e o bot volta antes de cada tiro)
		GetWorldTimerManager().SetTimer(CannonTimer, this, &AEAWGameMode::TestCannon, 6.f, true, 2.5f);
	}
	if (FParse::Param(Cmd, TEXT("EAWAutoTiro")) && NewPlayer && !AutoPC.IsValid())
	{
		AutoPC = NewPlayer;
		GetWorldTimerManager().SetTimer(AutoTimer, this, &AEAWGameMode::AutoFire, 0.1f, true, 0.5f);
	}

	// Testes automaticos: o mouse real (de quem esta usando o PC) nao mexe a camera.
	if (NewPlayer && (FParse::Param(Cmd, TEXT("EAWAutoTiro")) || FParse::Param(Cmd, TEXT("EAWAutoPegar")) || FParse::Param(Cmd, TEXT("EAWAutoAndar")) || FParse::Param(Cmd, TEXT("EAWRoteiroMov")) || FCString::Strifind(Cmd, TEXT("EAWAutoGolpe=")) != nullptr || FParse::Param(Cmd, TEXT("EAWAutoAtaque")) || FParse::Param(Cmd, TEXT("EAWAutoEspecial"))))
	{
		NewPlayer->SetIgnoreLookInput(true);
	}

	int32 Shots = 0;
	if (FParse::Value(Cmd, TEXT("EAWShots="), Shots) && Shots > 0 && ShotsLeft == 0)
	{
		float Every = 0.2f, Delay = 2.0f;
		FParse::Value(Cmd, TEXT("EAWShotEvery="), Every);
		FParse::Value(Cmd, TEXT("EAWShotDelay="), Delay);
		ShotsLeft = Shots;
		GetWorldTimerManager().SetTimer(ShotTimer, this, &AEAWGameMode::TakeShot, FMath::Max(0.05f, Every), true, FMath::Max(0.05f, Delay));
	}
}

void AEAWGameMode::SetupDuel(APlayerController* Viewer)
{
	AActor* Start = FindPlayerStart(Viewer);
	const FVector Center = Start ? Start->GetActorLocation() : FVector(0.f, 0.f, 100.f);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? -1.f : 1.f;
		float Half = 110.f;
		FParse::Value(FCommandLine::Get(), TEXT("EAWDueloDist="), Half);   // teste: comecam longe e vem trotando
		Half = FMath::Max(110.f, Half * 0.5f);
		const FVector Loc = Center + FVector(0.f, Side * Half, 0.f);
		const FRotator Rot = (Center - Loc).GetSafeNormal2D().Rotation();
		if (AEAWCharacter* Bot = SpawnSoldier(Loc, Rot, (uint8)i))   // duelo: um frances e um britanico
		{
			ConfigureBot(Bot);
			Bot->SetShowHitboxes(false);
		}
	}

	// Camera fixa de lado, um pouco acima, olhando o centro do duelo.
	const FVector CamLoc = Center + FVector(-250.f, 40.f, 30.f);
	ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (Center + FVector(0.f, 0.f, 10.f) - CamLoc).Rotation());
	if (Viewer && Cam)
	{
		Viewer->SetViewTarget(Cam);
	}
	UE_LOG(LogEAWCombat, Log, TEXT("Modo duelo: dois bots em %s"), *Center.ToString());
}

void AEAWGameMode::ConfigureBot(AEAWCharacter* Bot)
{
	if (!Bot)
	{
		return;
	}
	Bot->SpawnDefaultController();
	if (FParse::Param(FCommandLine::Get(), TEXT("EAWBotPassivo")))
	{
		if (AEAWBotController* AI = Cast<AEAWBotController>(Bot->GetController()))
		{
			AI->bPassive = true;
		}
	}
}

void AEAWGameMode::AutoAttack()
{
	APawn* Pawn = AutoPC.IsValid() ? AutoPC->GetPawn() : nullptr;
	AEAWCharacter* Soldier = Cast<AEAWCharacter>(Pawn);
	if (!Soldier)
	{
		return;
	}
	UMeleeCombatComponent* C = Soldier->GetCombat();
	switch (AutoStep++ % 5)
	{
	case 0: case 1: C->RequestSlash(); break;
	case 2: C->RequestAttack(EAttackDirection::Overhead); break;
	case 3: C->RequestAttack(EAttackDirection::Stab); break;
	default: C->RequestParry(); break;
	}
}

void AEAWGameMode::AutoSpecial()
{
	AEAWCharacter* Soldier = AutoPC.IsValid() ? Cast<AEAWCharacter>(AutoPC->GetPawn()) : nullptr;
	if (!Soldier || !Soldier->GetCombat())
	{
		return;
	}
	UMeleeCombatComponent* C = Soldier->GetCombat();
	AutoPhaseTime += 0.1f;
	switch (AutoPhase)
	{
	case 0:
	{
		// So carrega se ainda houver alguem vivo para acertar.
		bool bTarget = false;
		for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
		{
			bTarget |= *It != Soldier && It->GetWounds() && It->GetWounds()->CanFight();
		}
		if (bTarget && C->GetState() == EMeleeState::Idle && AutoPhaseTime > 1.0f) { C->RequestChargeStart(); AutoPhase = 1; AutoPhaseTime = 0.f; }
		break;
	}
	case 1: if (C->GetChargeAlpha() >= 1.f) { C->RequestChargeRelease(true, EAttackDirection::Special); AutoPhase = 2; AutoPhaseTime = 0.f; } break;
	default: if (AutoPhaseTime > 4.0f) { AutoPhase = 0; AutoPhaseTime = 0.f; } break;
	}
}

void AEAWGameMode::TestCannon()
{
	FString Alvo;
	FParse::Value(FCommandLine::Get(), TEXT("EAWTesteCanhao="), Alvo);
	AEAWCharacter* Bot = nullptr;
	for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsPlayerControlled()) { Bot = *It; break; }
	}
	if (!Bot) return;
	static const TCHAR* Todos[] = { TEXT("PernaE"), TEXT("PernaD"), TEXT("BracoE"), TEXT("BracoD"), TEXT("Cabeca"), TEXT("Tronco"), TEXT("CanelaE") };
	if (Alvo != TEXT("Todos") && CannonShot > 0) return;   // um tiro so (o bot fica agonizando/caido para ver)
	if (Alvo == TEXT("Todos"))
	{
		Alvo = Todos[CannonShot % 7];
		if (CannonShot > 0) Bot->EAWReset();   // o bot volta inteiro antes do proximo tiro
	}
	++CannonShot;
	FireCannonAt(Bot, Alvo);
}

void AEAWGameMode::FireCannonAt(AEAWCharacter* Bot, const FString& Alvo)
{
	if (!Bot) return;
	// osso alvo: meio do osso (coxa, braco) ou o proprio osso (cabeca, tronco)
	struct FAlvo { const TCHAR* Nome; const TCHAR* A; const TCHAR* B; };
	static const FAlvo Mapa[] = { { TEXT("PernaE"), TEXT("thigh_l"), TEXT("calf_l") }, { TEXT("PernaD"), TEXT("thigh_r"), TEXT("calf_r") },
		{ TEXT("CanelaE"), TEXT("calf_l"), TEXT("foot_l") }, { TEXT("BracoE"), TEXT("upperarm_l"), TEXT("lowerarm_l") },
		{ TEXT("BracoD"), TEXT("upperarm_r"), TEXT("lowerarm_r") }, { TEXT("Cabeca"), TEXT("head"), TEXT("head") },
		{ TEXT("Tronco"), TEXT("spine_02"), TEXT("spine_03") } };
	const FAlvo* M = &Mapa[0];
	for (const FAlvo& F : Mapa) { if (Alvo == F.Nome) { M = &F; break; } }
	USkeletalMeshComponent* Mesh = Bot->GetMesh();
	const FVector Target = (Mesh->GetSocketLocation(M->A) + Mesh->GetSocketLocation(M->B)) * 0.5f;
	// O cubo fica a 15 m, do lado do alvo (perna/braco esquerdo: lado esquerdo do bot), na altura do alvo.
	const bool bLeftSide = Alvo.EndsWith(TEXT("E"));
	const FVector Side = bLeftSide ? -Bot->GetActorRightVector() : Bot->GetActorRightVector();
	// camera de teste a 4 m do bot, de frente para ele (ve o membro saindo e o sangue)
	if (CannonShot == 1)
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			const FVector Look = Bot->GetActorLocation() + FVector(0.f, 0.f, -20.f);
			const FVector CamLoc = Look + Bot->GetActorForwardVector() * 270.f + FVector(0.f, 0.f, 50.f);
			if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (Look - CamLoc).Rotation()))
			{
				Cam->GetCameraComponent()->SetFieldOfView(75.f);
				PC->SetViewTarget(Cam);
			}
		}
	}
	const FVector From = Target + Side * 1500.f;
	if (!CannonCube.IsValid())
	{
		if (AStaticMeshActor* Cube = GetWorld()->SpawnActor<AStaticMeshActor>(From, FRotator::ZeroRotator))
		{
			Cube->SetMobility(EComponentMobility::Movable);
			if (UStaticMesh* CM = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				Cube->GetStaticMeshComponent()->SetStaticMesh(CM);
			}
			Cube->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Cube->SetActorScale3D(FVector(0.6f));
			CannonCube = Cube;
		}
	}
	else
	{
		CannonCube->SetActorLocation(From);
	}
	float Vel = 390.f;   // m/s (Gribeauval 12 libras)
	FParse::Value(FCommandLine::Get(), TEXT("EAWCanhaoVel="), Vel);
	UE_LOG(LogEAWCombat, Log, TEXT("teste canhao: alvo %s (%s)"), *Alvo, M->A);
	AEAWCannonBall::Fire(GetWorld(), From - Side * 40.f, (Target - From).GetSafeNormal() * Vel * 100.f);
}

void AEAWGameMode::AutoFire()
{
	AEAWCharacter* Soldier = AutoPC.IsValid() ? Cast<AEAWCharacter>(AutoPC->GetPawn()) : nullptr;
	if (!Soldier || !Soldier->GetFirearm())
	{
		return;
	}
	UEAWFirearmComponent* F = Soldier->GetFirearm();
	AutoPhaseTime += 0.1f;
	// -EAWMirarPescoco: aponta para o pescoco do soldado mais proximo (teste da morte por tiro no pescoco).
	// -EAWMirarOsso=spine_03 (ou head...): aponta para esse osso (teste das mortes por direcao / cabeca esfacelada).
	FString MirarOsso;
	const bool bMirarOsso = FParse::Value(FCommandLine::Get(), TEXT("EAWMirarOsso="), MirarOsso);
	if (AutoPhase <= 1 && (bMirarOsso || FParse::Param(FCommandLine::Get(), TEXT("EAWMirarPescoco"))))
	{
		AEAWCharacter* Best = nullptr;
		for (TActorIterator<AEAWCharacter> It(GetWorld()); It; ++It)
		{
			if (*It != Soldier && (!Best || Soldier->GetDistanceTo(*It) < Soldier->GetDistanceTo(Best)))
			{
				Best = *It;
			}
		}
		if (Best)
		{
			FVector Origin, Dir;
			Soldier->GetShotAim(Origin, Dir);
			const FVector Neck = bMirarOsso ? Best->GetMesh()->GetSocketLocation(FName(*MirarOsso))
				: (Best->GetMesh()->GetSocketLocation(TEXT("neck_01")) + Best->GetMesh()->GetSocketLocation(TEXT("head"))) * 0.5f;
			AutoPC->SetControlRotation((Neck - Origin).Rotation());
		}
	}
	switch (AutoPhase)
	{
	case 0: if (AutoPhaseTime > 1.0f && F->GetState() == EFirearmState::Lowered) { F->RequestAim(true); AutoPhase = 1; AutoPhaseTime = 0.f; } break;
	case 1: if (F->GetState() == EFirearmState::Aiming && AutoPhaseTime > 1.5f) { F->RequestFire(); AutoPhase = 2; AutoPhaseTime = 0.f; } break;
	case 2: if (AutoPhaseTime > 1.5f) { F->RequestAim(false); AutoPhase = 3; AutoPhaseTime = 0.f; } break;
	case 3: if (AutoPhaseTime > 0.7f) { F->RequestReload(); AutoPhase = 4; AutoPhaseTime = 0.f; } break;
	default: if (F->IsLoaded() && F->GetState() == EFirearmState::Lowered) { AutoPhase = 0; AutoPhaseTime = 0.f; } break;
	}
}

void AEAWGameMode::TakeShot()
{
	if (ShotsLeft <= 0)
	{
		GetWorldTimerManager().ClearTimer(ShotTimer);
		FPlatformMisc::RequestExit(false);
		return;
	}
	const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Testes"), FString::Printf(TEXT("shot_%03d.png"), ShotIndex++));
	FScreenshotRequest::RequestScreenshot(File, false, false);
	--ShotsLeft;
}

AEAWCharacter* AEAWGameMode::SpawnBotNear(APawn* Near)
{
	if (!Near)
	{
		return nullptr;
	}

	const FVector Forward = Near->GetActorForwardVector().GetSafeNormal2D();
	// Com o campo de teste (-EAWCampo) o bot nasce longe (35 m) e vem andando, atira e depois luta; sem o campo o chao acaba
	// a ~5 m, entao nasce a 3 m. -EAWBotDist=N escolhe a distancia. Varios bots (tecla B): espalhados de lado.
	bool bField = false;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It) { if (It->ActorHasTag(TEXT("EAWCampo")) || It->IsA<ALandscapeProxy>()) { bField = true; break; } }   // terreno (Teste_Terreno) conta como campo
	float Dist = bField ? 3500.f : 300.f;
	FParse::Value(FCommandLine::Get(), TEXT("EAWBotDist="), Dist);
	static int32 BotIndex = 0;
	const FVector SideOffset = FVector::CrossProduct(FVector::UpVector, Forward) * (bField ? 400.f * ((BotIndex % 2) ? 1.f : -1.f) * ((BotIndex + 1) / 2) : 0.f);
	++BotIndex;
	const FVector Location = Near->GetActorLocation() + Forward * Dist + SideOffset + FVector(0.f, 0.f, 20.f);
	const FRotator Rotation = (-Forward).Rotation();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AEAWCharacter* Bot = SpawnSoldier(Location, Rotation, NacaoDoBot());
	ConfigureBot(Bot);
	return Bot;
}

void AEAWGameMode::SetupVitrine(APlayerController* Viewer, const FString& Filtro)
{
	TArray<FString> Filtros;
	Filtro.ParseIntoArray(Filtros, TEXT(","), true);
	FAssetRegistryModule& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	TArray<FAssetData> Assets;
	AR.Get().ScanPathsSynchronous({ TEXT("/Game/Personagem/Combate") }, true);   // no -game do editor a varredura e assincrona
	AR.Get().GetAssetsByPath(FName(TEXT("/Game/Personagem/Combate")), Assets, false);
	// "=Nome" no filtro: animacao antiga de /Game/Personagem com esse nome exato (para comparar).
	for (const FString& F : Filtros)
	{
		if (F.StartsWith(TEXT("=")))
		{
			if (UAnimSequence* Old = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Personagem/%s.%s"), *F.Mid(1), *F.Mid(1)))) VitrineAnims.Add(Old);
		}
	}
	Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
	for (const FAssetData& A : Assets)
	{
		const FString N = A.AssetName.ToString();
		bool bOk = Filtros.Num() == 0;
		for (const FString& F : Filtros) bOk |= !F.StartsWith(TEXT("=")) && N.Contains(F);
		bool bPontes = false;
		for (const FString& F : Filtros) bPontes |= F.Contains(TEXT("Combo")) || F.Contains(TEXT("ParaDefesa"));
		if (!bOk || N.EndsWith(TEXT("_FP")) || (!bPontes && (N.Contains(TEXT("Combo_")) || N.Contains(TEXT("ParaDefesa"))))) continue;
		if (UAnimSequence* S = Cast<UAnimSequence>(A.GetAsset())) VitrineAnims.Add(S);
	}
	AActor* Start = FindPlayerStart(Viewer);
	const FVector Center = Start ? Start->GetActorLocation() : FVector(0.f, 0.f, 100.f);
	VitrineSoldier = SpawnSoldier(Center, FRotator::ZeroRotator, NacaoDoJogador(0));
	// Camera de frente e um pouco de lado (3/4), na altura do peito.
	const FVector CamLoc = Center + FVector(280.f, -180.f, 25.f);
	if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (Center + FVector(0.f, 0.f, 5.f) - CamLoc).Rotation()))
	{
		Cam->GetCameraComponent()->SetFieldOfView(60.f);
		if (Viewer) Viewer->SetViewTarget(Cam);
	}
	UE_LOG(LogEAWCombat, Log, TEXT("Vitrine: %d animacoes (%s)"), VitrineAnims.Num(), *Filtro);
	GetWorldTimerManager().SetTimer(VitrineTimer, this, &AEAWGameMode::VitrineStep, 0.35f, true, 1.5f);
}

void AEAWGameMode::VitrineStep()
{
	AEAWCharacter* S = VitrineSoldier.Get();
	if (!S || VitrineIndex >= VitrineAnims.Num())
	{
		GetWorldTimerManager().ClearTimer(VitrineTimer);
		FPlatformMisc::RequestExit(false);
		return;
	}
	UAnimSequence* A = VitrineAnims[VitrineIndex];
	if (!bVitrineShot)
	{
		// Pose no "impacto": golpe ~48% do tempo, correndo ~38%, defesas e reacoes ~30%, esquiva ~40%, pontes no meio.
		const FString N = A->GetName();
		TArray<FString> Partes;
		N.ParseIntoArray(Partes, TEXT("_"), true);
		const FString Fam = Partes.Num() > 1 ? Partes[1] : FString(TEXT("Sabre"));
		const float Frac = (N.Contains(TEXT("Defesa_")) || N.Contains(TEXT("Reacao")) || N.Contains(TEXT("Atordoado")) || N.Contains(TEXT("Desvio"))) ? 0.3f
			: N.Contains(TEXT("Esquiva")) ? 0.4f : N.Contains(TEXT("Correndo")) ? 0.38f
			: (N.Contains(TEXT("Combo_")) || N.Contains(TEXT("ParaDefesa"))) ? 0.5f : 0.48f;
		S->VitrinePose(A, A->SequenceLength * Frac, Fam);
		bVitrineShot = true;
	}
	else
	{
		const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Testes"), TEXT("vitrine"), A->GetName() + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(File, false, false);
		bVitrineShot = false;
		++VitrineIndex;
	}
}
