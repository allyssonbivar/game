#include "Animation/EAWAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"
#include "EAWCharacter.h"
#include "Combat/MeleeCombatComponent.h"
#include "Weapons/EAWFirearmComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	/** Mola critica (solucao exata): X segue Target sem passar e sem tranco no comeco nem no fim. Omega maior = mais rapida
	 *  (chega a ~95% em ~4,7/Omega s). Substitui o FInterpTo, que comeca na velocidade maxima (o "pulo" medido ao partir/parar). */
	void SpringTo(float& X, float& V, float Target, float Omega, float Dt)
	{
		const float E = FMath::Exp(-Omega * Dt);
		const float Change = X - Target;
		const float Temp = (V + Omega * Change) * Dt;
		V = (V - Omega * Temp) * E;
		X = Target + (Change + Temp) * E;
	}

	void SamplePose(UAnimSequence* Anim, float Time, FPoseContext& Ctx)
	{
		if (Anim)
		{
			// UE 4.26+: pose, curvas e atributos vao juntos.
			FAnimationPoseData PoseData(Ctx);
			Anim->GetAnimationPose(PoseData, FAnimExtractContext(Time, false));
		}
		else
		{
			Ctx.Pose.ResetToRefPose();
		}
	}

	/** Acc = lerp(Acc, Other, Alpha), osso a osso. */
	void LerpPose(FCompactPose& Acc, const FCompactPose& Other, float Alpha)
	{
		if (Alpha <= 0.f)
		{
			return;
		}
		for (FCompactPoseBoneIndex I : Acc.ForEachBoneIndex())
		{
			FTransform R;
			R.Blend(Acc[I], Other[I], FMath::Min(Alpha, 1.f));
			Acc[I] = R;
		}
	}
}

// ---------------------------------------------------------------------------
// Thread do jogo
// ---------------------------------------------------------------------------

float UEAWAnimInstance::SegmentTime(const FEAWSegment& S, float Elapsed) const
{
	if (!S.Anim)
	{
		return 0.f;
	}
	const float Len = FMath::Max(S.End - S.Start, KINDA_SMALL_NUMBER);
	float T = Elapsed * S.Rate;
	T = S.bLoop ? FMath::Fmod(T, Len) : FMath::Min(T, Len);
	return S.Start + T;
}

void UEAWAnimInstance::SetCombatSegment(UAnimSequence* Anim, float Start, float End, float Duration, bool bLoop, bool bFullBody)
{
	// Continuacao da mesma animacao (preparacao -> golpe -> volta): o tempo e continuo, nao ha o que misturar.
	// Antes a mistura de 0,12 s segurava a mao no fim da preparacao durante quase todo o golpe (a estocada da faca
	// dura 0,17 s): a mao ficava ~20 cm atras e a direita e a lamina passava ao lado do alvo.
	const bool bContinues = Seg.Anim && Seg.Anim == Anim && !Seg.bLoop && FMath::Abs(SegmentTime(Seg, SegElapsed) - Start) < 0.05f;
	// Trecho trocado no mesmo quadro em que comecou (ex.: a troca de arma poe a guarda e logo em seguida o sacar): a mistura
	// continua vindo do trecho anterior a ele (senao a pose pulava para a guarda por um instante).
	const bool bJustStarted = SegElapsed <= KINDA_SMALL_NUMBER;
	if (Seg.Anim && !bContinues && !bJustStarted)
	{
		// O trecho atual congela onde esta e some em 0,1 s (sem "pulo" de pose).
		PrevSeg = Seg;
		PrevSegElapsed = SegElapsed;
		PrevSegTime = SegmentTime(Seg, SegElapsed);
		PrevBlend = 0.f;
	}
	Seg.Anim = Anim;
	Seg.Start = Start;
	Seg.End = End;
	Seg.bLoop = bLoop;
	Seg.bFullBody = bFullBody;
	Seg.Rate = Duration > KINDA_SMALL_NUMBER ? (End - Start) / Duration : 1.f;
	SegElapsed = 0.f;
}

void UEAWAnimInstance::TickValues(float Dt, FEAWAnimFrame& Out)
{
	SegElapsed += Dt;
	// Mistura de 0,12 s entre trechos; o anterior continua tocando ate sumir (antes congelava no quadro da troca).
	PrevBlend = FMath::Min(1.f, PrevBlend + Dt / 0.12f);
	PrevSegElapsed += Dt;
	PrevSegTime = SegmentTime(PrevSeg, PrevSegElapsed);

	// Velocidade no referencial do personagem.
	const APawn* Pawn = TryGetPawnOwner();
	FVector Local = FVector::ZeroVector;
	bool bCombatIdle = true;
	bool bCrouched = false;
	if (Pawn)
	{
		const FVector V = Pawn->GetVelocity();
		Local = Pawn->GetActorTransform().InverseTransformVectorNoScale(FVector(V.X, V.Y, 0.f));
		if (const AEAWCharacter* Soldier = Cast<AEAWCharacter>(Pawn))
		{
			bCombatIdle = Soldier->GetCombat() && Soldier->GetCombat()->GetState() == EMeleeState::Idle;
			bCrouched = Soldier->bIsCrouched;
		}
	}
	float Speed = Local.Size2D();

	// Torcao do tronco: a mira esta a frente do corpo (o corpo vira atras, ver AEAWCharacter::UpdateBodyTurn).
	float YawRate = 0.f;
	if (Pawn)
	{
		const float ActorYaw = Pawn->GetActorRotation().Yaw;
		const float AimWorldYaw = Pawn->Controller ? Pawn->GetControlRotation().Yaw : Pawn->GetBaseAimRotation().Yaw;
		// O tronco segue a mira com uma mola curta (~0,13 s): quando o mouse para ou comeca, a torcao nao inverte num quadro.
		const float AimTarget = FMath::Clamp(FRotator::NormalizeAxis(AimWorldYaw - ActorYaw), -90.f, 90.f);
		SpringTo(AimYawSmooth, AimYawVel, AimTarget, 35.f, Dt);   // 35: atraso pequeno (6 graus a 100 graus/s) - o golpe segue a mira
		AimYaw = FMath::Clamp(AimYawSmooth, -90.f, 90.f);
		if (bHavePrevYaw && Dt > 0.f)
		{
			YawRate = FRotator::NormalizeAxis(ActorYaw - PrevActorYaw) / Dt;
		}
		PrevActorYaw = ActorYaw;
		bHavePrevYaw = true;
	}
	// Virar no lugar: passinhos de lado (a velocidade do giro vira um passo virtual), em vez de patinar.
	if (Speed < 20.f && FMath::Abs(YawRate) > 40.f)
	{
		const float Step = FMath::Min(110.f, FMath::Abs(YawRate) * 0.45f);
		Local = FVector(0.f, YawRate > 0.f ? Step : -Step, 0.f);
		Speed = Step;
	}

	// 8 direcoes por angulo (0 = frente, 90 = direita): mistura so as duas vizinhas, com troca suave.
	// Antes eram 4 direcoes somadas por componente: a diagonal misturava frente + lado e o pe escorregava ~1,5 m/s.
	const bool bStarting = LocoWeight < 0.02f && Speed > 5.f;
	if (Speed > 5.f)
	{
		float Ang = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
		if (Ang < 0.f) Ang += 360.f;
		const int32 I0 = FMath::FloorToInt(Ang / 45.f) % 8;
		const int32 I1 = (I0 + 1) % 8;
		const float Frac = Ang / 45.f - FMath::FloorToFloat(Ang / 45.f);
		float W[8] = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
		W[I0] = 1.f - Frac; W[I1] += Frac;
		for (int32 i = 0; i < 8; ++i)
		{
			// Partindo do parado: ja comeca na direcao certa (nao "gira" as pernas a partir da frente).
			if (bStarting) { DirW[i] = W[i]; DirWVel[i] = 0.f; }
			else { SpringTo(DirW[i], DirWVel[i], W[i], 11.f, Dt); DirW[i] = FMath::Max(0.f, DirW[i]); }
		}
	}
	// Sem a animacao da diagonal, o peso vai metade para cada vizinha.
	float W8[8];
	for (int32 i = 0; i < 8; ++i) W8[i] = DirW[i];
	const int32 DiagIdx[4] = { 1, 7, 3, 5 };   // FD, FE, TD, TE
	for (int32 k = 0; k < 4; ++k)
	{
		if (!WalkDiag[k])
		{
			const int32 i = DiagIdx[k];
			W8[(i + 7) % 8] += W8[i] * 0.5f; W8[(i + 1) % 8] += W8[i] * 0.5f; W8[i] = 0.f;
		}
	}

	// Passo sincronizado: a fase anda na proporcao da velocidade real / velocidade da animacao.
	const float Speed8[8] = { SpeedForward, SpeedDiagFwd, SpeedSide, SpeedDiagBack, SpeedBack, SpeedDiagBack, SpeedSide, SpeedDiagFwd };
	float Natural = 0.f;
	for (int32 i = 0; i < 8; ++i) Natural += W8[i] * Speed8[i];
	Natural = FMath::Max(1.f, Natural);
	if (bStarting)
	{
		// Comeca o passo com o pe direito a frente, como na guarda (sem trocar os pes no primeiro quadro).
		WalkPhase = 0.5f;
	}
	// Ciclo do passo: media das duracoes das animacoes que estao tocando (as da referencia tem 1,3-1,5 s cada direcao).
	float CycleEff = 0.f, CycleW = 0.f;
	{
		UAnimSequence* A8[8] = { WalkForward, WalkDiag[0], WalkRight, WalkDiag[2], WalkBack, WalkDiag[3], WalkLeft, WalkDiag[1] };
		for (int32 i = 0; i < 8; ++i) if (A8[i] && W8[i] > 0.f) { CycleEff += W8[i] * A8[i]->SequenceLength; CycleW += W8[i]; }
	}
	const float WalkCycleNow = (bUseClipCycles && CycleW > 0.01f) ? CycleEff / CycleW : WalkCycle;
	WalkPhase = FMath::Fmod(WalkPhase + Dt * (Speed / Natural) / WalkCycleNow, 1.f);
	RunPhase = FMath::Fmod(RunPhase + Dt * (Speed / SpeedRun) / RunCycle, 1.f);

	// Andando/parando em guarda: mola (sem tranco). Durante os golpes, a mistura antiga: a investida e o alcance de cada golpe
	// - e do golpe especial, que nao pode mudar - foram medidos com ela (com a mola o especial parava antes do alvo).
	if (bCombatIdle)
	{
		SpringTo(LocoWeight, LocoWeightVel, FMath::Clamp(Speed / 40.f, 0.f, 1.f), 13.f, Dt);
	}
	else
	{
		LocoWeight = FMath::FInterpTo(LocoWeight, FMath::Clamp(Speed / 40.f, 0.f, 1.f), Dt, 10.f);
		LocoWeightVel = 0.f;
	}
	LocoWeight = FMath::Clamp(LocoWeight, 0.f, 1.f);
	// Agachado: desce/sobe em 0,25 s; o passo agachado sincroniza com a velocidade como o andar.
	CrouchWeight = FMath::FInterpConstantTo(CrouchWeight, (bCrouched && CrouchIdle) ? 1.f : 0.f, Dt, 4.f);
	// Agachado tem 4 direcoes: F, T, E, D (as diagonais se dividem entre as vizinhas).
	const float CW[4] = { DirW[0] + 0.5f * (DirW[1] + DirW[7]), DirW[4] + 0.5f * (DirW[3] + DirW[5]),
		DirW[6] + 0.5f * (DirW[5] + DirW[7]), DirW[2] + 0.5f * (DirW[1] + DirW[3]) };
	const float CrouchNatural = FMath::Max(1.f, CW[0] * CrouchSpeedForward + CW[1] * CrouchSpeedBack + (CW[2] + CW[3]) * CrouchSpeedSide);
	CrouchPhase = FMath::Fmod(CrouchPhase + Dt * (Speed / CrouchNatural) / CrouchCycle, 1.f);
	CrouchIdleTime += Dt;
	if (CrouchIdle && CrouchIdle->SequenceLength > 0.f)
	{
		CrouchIdleTime = FMath::Fmod(CrouchIdleTime, CrouchIdle->SequenceLength);
	}
	// Correr: para a frente e, com as animacoes da referencia, tambem nas diagonais da frente (de lado e para tras usa o andar).
	float RunTarget = FMath::Clamp((Local.X - 330.f) / 120.f, 0.f, 1.f);
	float RunFwd = 1.f, RunD[2] = { 0.f, 0.f };
	if (RunDiag[0] && RunDiag[1])
	{
		const float F = DirW[0], FD = DirW[1], FE = DirW[7], Sum = F + FD + FE;
		RunTarget = FMath::Clamp((Speed - 330.f) / 120.f, 0.f, 1.f) * FMath::Clamp(Sum, 0.f, 1.f);
		if (Sum > 0.01f) { RunFwd = F / Sum; RunD[0] = FD / Sum; RunD[1] = FE / Sum; }
	}
	RunWeight = FMath::FInterpTo(RunWeight, RunTarget, Dt, 8.f);
	UpperRunWeight = FMath::FInterpTo(UpperRunWeight, (bCombatIdle && bAllowUpperRun && !bCrouched) ? RunWeight : 0.f, Dt, 12.f);

	Out.Combat = Seg.Anim;
	Out.CombatTime = SegmentTime(Seg, SegElapsed);
	Out.Prev = PrevBlend < 1.f ? PrevSeg.Anim : nullptr;
	Out.PrevTime = PrevSegTime;
	Out.PrevBlend = PrevBlend * PrevBlend * (3.f - 2.f * PrevBlend);   // curva em S: comeca e termina sem tranco
	Out.Loco[0] = WalkForward; Out.Loco[1] = WalkBack; Out.Loco[2] = WalkLeft; Out.Loco[3] = WalkRight; Out.Loco[4] = Run;
	Out.RunDiag[0] = RunDiag[0]; Out.RunDiag[1] = RunDiag[1]; Out.RunFwdW = RunFwd; Out.RunDiagW[0] = RunD[0]; Out.RunDiagW[1] = RunD[1];
	Out.LocoW[0] = W8[0]; Out.LocoW[1] = W8[4]; Out.LocoW[2] = W8[6]; Out.LocoW[3] = W8[2];
	for (int32 k = 0; k < 4; ++k)
	{
		Out.Diag[k] = WalkDiag[k];
		Out.DiagW[k] = W8[DiagIdx[k]];
		Out.CrouchW[k] = CW[k];
	}
	Out.WalkPhase01 = WalkPhase;
	Out.WalkTime = WalkPhase * WalkCycle;
	Out.RunTime = RunPhase * RunCycle;
	Out.LocoWeight = LocoWeight;
	Out.RunWeight = RunWeight;
	Out.UpperRunWeight = UpperRunWeight;
	// Entrada no corpo inteiro (chute, golpe de salto, esquiva) mais rapida que a saida: o chute recolhe a perna em 0,13 s e
	// com a mola de 20 a perna ainda vinha meio do andar (o passo do chute conta como andar) e parecia dobrar.
	SpringTo(FullBody, FullBodyVel, Seg.bFullBody ? 1.f : 0.f, Seg.bFullBody ? 45.f : 20.f, Dt);
	// Balanco do tronco no passo: cheio andando em guarda, menor atacando/defendendo/recarregando, quase nada mirando.
	{
		float Activity = 1.f;
		if (const AEAWCharacter* Soldier = Cast<AEAWCharacter>(TryGetPawnOwner()))
		{
			if (Soldier->GetCombat() && Soldier->GetCombat()->GetState() != EMeleeState::Idle) Activity = 0.35f;
			if (const UEAWFirearmComponent* Gun = Soldier->GetFirearm())
			{
				const EFirearmState FS = Gun->GetState();
				if (FS == EFirearmState::Aiming || FS == EFirearmState::Raising || FS == EFirearmState::Firing) Activity = 0.15f;
				else if (FS == EFirearmState::Reloading) Activity = 0.6f;
			}
		}
		const float Target = FMath::Clamp(Speed / 300.f, 0.f, 1.2f) * Activity * (1.f - FullBody) * (1.f - 0.4f * CrouchWeight) * (1.f - 0.6f * UpperRunWeight);
		SpringTo(SwayW, SwayVel, Target, 8.f, Dt);
		Out.SwayWeight = FMath::Clamp(SwayW, 0.f, 1.2f) * LocoWeight;
	}
	Out.FullBodyWeight = FMath::Clamp(FullBody, 0.f, 1.f);
	// Pulo (item 5, pernas da referencia): subindo -> fim do impulso; caindo -> no ar (laco); ao tocar o chao -> preparar o
	// pouso (o quadril desce para amortecer) e pousar. Pequenos degraus (menos de 0,25 s no ar) nao tocam o pouso.
	{
		const ACharacter* Ch = Cast<ACharacter>(Pawn);
		const UCharacterMovementComponent* Mv = Ch ? Ch->GetCharacterMovement() : nullptr;
		const bool bFalling = Mv && Mv->IsFalling();
		const float VZ = Pawn ? Pawn->GetVelocity().Z : 0.f;
		UAnimSequence* JA = nullptr; float JT = 0.f; float JTarget = 0.f;
		if (bFalling && JumpAir)
		{
			if (!bWasFalling) AirTime = 0.f;
			AirTime += Dt;
			if (VZ > 50.f && JumpUp) { JA = JumpUp; JT = FMath::Min(JumpUp->SequenceLength, JumpUp->SequenceLength * 0.45f + AirTime); }
			else { JA = JumpAir; JT = FMath::Fmod(AirTime, FMath::Max(0.05f, JumpAir->SequenceLength)); }
			JTarget = AirTime > 0.08f ? 1.f : 0.f;
		}
		else
		{
			if (bWasFalling && AirTime > 0.25f) LandTime = 0.f;
			LandTime += Dt;
			const float PreLen = JumpPre ? JumpPre->SequenceLength * 0.55f : 0.f;
			const float LandLen = JumpLand ? JumpLand->SequenceLength : 0.f;
			if (JumpPre && LandTime < PreLen) { JA = JumpPre; JT = JumpPre->SequenceLength * 0.45f + LandTime; JTarget = 1.f; }
			else if (JumpLand && LandTime < PreLen + LandLen) { JA = JumpLand; JT = LandTime - PreLen; JTarget = 1.f - (LandTime - PreLen) / FMath::Max(0.01f, LandLen); }
		}
		bWasFalling = bFalling;
		SpringTo(JumpW, JumpWVel, JTarget, 30.f, Dt);
		Out.Jump = JA; Out.JumpTime = JT;
		Out.JumpWeight = JA ? FMath::Clamp(JumpW, 0.f, 1.f) * (1.f - FMath::Clamp(FullBody, 0.f, 1.f)) : 0.f;
	}
	Out.AimYaw = AimYaw;
	Out.CrouchIdle = CrouchIdle;
	for (int32 i = 0; i < 4; ++i)
	{
		Out.CrouchWalk[i] = CrouchWalk[i];
	}
	Out.CrouchIdleTime = CrouchIdleTime;
	Out.CrouchTime = CrouchPhase * CrouchCycle;
	Out.CrouchWeight = CrouchWeight;
}

// ---------------------------------------------------------------------------
// Thread de animacao
// ---------------------------------------------------------------------------

void FEAWAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (UEAWAnimInstance* Inst = Cast<UEAWAnimInstance>(InAnimInstance))
	{
		Inst->TickValues(DeltaSeconds, Data);
	}
}

bool FEAWAnimProxy::Evaluate(FPoseContext& Output)
{
	FCompactPose& Out = Output.Pose;
	if (!Data.Combat)
	{
		Out.ResetToRefPose();
		return true;
	}

	// Mascara: spine_01 e todos os filhos = tronco/bracos.
	const FBoneContainer& Bones = Out.GetBoneContainer();
	if (UpperMask.Num() != Out.GetNumBones())
	{
		const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
		const int32 Spine = Ref.FindBoneIndex(TEXT("spine_01"));
		const int32 Arma = Ref.FindBoneIndex(TEXT("arma"));   // ossos da arma longa: sempre da camada de combate
		const int32 Pist = Ref.FindBoneIndex(TEXT("pistola"));   // idem para a pistola
		UpperMask.SetNumZeroed(Out.GetNumBones());
		for (FCompactPoseBoneIndex I : Out.ForEachBoneIndex())
		{
			const int32 MeshIndex = Bones.MakeMeshPoseIndex(I).GetInt();
			const bool bUpper = Spine != INDEX_NONE && (MeshIndex == Spine || Ref.BoneIsChildOf(MeshIndex, Spine));
			const bool bArma = Arma != INDEX_NONE && (MeshIndex == Arma || Ref.BoneIsChildOf(MeshIndex, Arma));
			const bool bPist = Pist != INDEX_NONE && (MeshIndex == Pist || Ref.BoneIsChildOf(MeshIndex, Pist));
			UpperMask[I.GetInt()] = (bUpper || bArma || bPist) ? 1 : 0;
		}
	}

	// Combate (com transicao a partir do trecho anterior).
	FPoseContext CombatPose(this);
	SamplePose(Data.Combat, Data.CombatTime, CombatPose);
	if (Data.Prev && Data.PrevBlend < 1.f)
	{
		FPoseContext PrevPose(this);
		SamplePose(Data.Prev, Data.PrevTime, PrevPose);
		LerpPose(PrevPose.Pose, CombatPose.Pose, Data.PrevBlend);
		CombatPose.Pose = PrevPose.Pose;
	}

	// Movimento: mistura das 4 direcoes + corrida.
	const bool bLoco = Data.LocoWeight > 0.01f && Data.Loco[0];
	FPoseContext LocoPose(this);
	if (bLoco)
	{
		float Acc = 0.f;
		bool bFirst = true;
		for (int32 i = 0; i < 8; ++i)
		{
			UAnimSequence* A = i < 4 ? Data.Loco[i] : Data.Diag[i - 4];
			const float W = i < 4 ? Data.LocoW[i] : Data.DiagW[i - 4];
			if (W < 0.01f || !A)
			{
				continue;
			}
			const float Time = Data.WalkPhase01 * A->SequenceLength;
			if (bFirst)
			{
				SamplePose(A, Time, LocoPose);
				bFirst = false;
				Acc = W;
				continue;
			}
			FPoseContext P(this);
			SamplePose(A, Time, P);
			Acc += W;
			LerpPose(LocoPose.Pose, P.Pose, W / Acc);
		}
		if (Data.RunWeight > 0.01f && Data.Loco[4])
		{
			FPoseContext P(this);
			SamplePose(Data.Loco[4], Data.RunTime, P);
			// diagonais da frente (referencia): cada uma tocada na sua duracao, na mesma fase
			float RunAcc = Data.RunFwdW;
			for (int32 k = 0; k < 2; ++k)
			{
				if (!Data.RunDiag[k] || Data.RunDiagW[k] < 0.01f) continue;
				FPoseContext D(this);
				SamplePose(Data.RunDiag[k], Data.RunTime / FMath::Max(0.01f, Data.Loco[4]->SequenceLength) * Data.RunDiag[k]->SequenceLength, D);
				RunAcc += Data.RunDiagW[k];
				if (RunAcc <= 0.f) { P.Pose = D.Pose; continue; }
				LerpPose(P.Pose, D.Pose, Data.RunDiagW[k] / RunAcc);
			}
			LerpPose(LocoPose.Pose, P.Pose, Data.RunWeight);
		}
	}

	// Monta: pernas seguem o movimento; tronco segue o combate (ou a corrida, se correndo sem lutar).
	for (FCompactPoseBoneIndex I : Out.ForEachBoneIndex())
	{
		FTransform T = CombatPose.Pose[I];
		if (bLoco)
		{
			// Chute/golpe de salto: as pernas tambem seguem o golpe (FullBodyWeight tira o movimento das pernas).
			const float W = UpperMask[I.GetInt()] ? Data.UpperRunWeight : Data.LocoWeight * (1.f - Data.FullBodyWeight);
			if (W > 0.f)
			{
				FTransform R;
				R.Blend(T, LocoPose.Pose[I], FMath::Min(W, 1.f));
				T = R;
			}
		}
		Out[I] = T;
	}
	const FReferenceSkeleton& RefSk = Bones.GetReferenceSkeleton();
	const FCompactPoseBoneIndex Pelvis = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(RefSk.FindBoneIndex(TEXT("pelvis"))));

	// O giro do quadril do golpe passa para a coluna quando as pernas vem do movimento. Na investida do golpe o soldado
	// "anda" (velocidade > 40 cm/s) e o quadril vinha da animacao de andar: o giro do quadril do golpe (o quadril puxa o
	// tronco) se perdia e a mao caia ~20 cm para o lado (a estocada da faca passava ao lado do alvo).
	if (bLoco && Pelvis.GetInt() != INDEX_NONE)
	{
		const FCompactPoseBoneIndex S1 = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(RefSk.FindBoneIndex(TEXT("spine_01"))));
		const float WUpper = 1.f - FMath::Min(Data.UpperRunWeight, 1.f);   // correndo sem lutar: o tronco e da corrida
		if (S1.GetInt() != INDEX_NONE && Out.GetParentBoneIndex(S1) == Pelvis && WUpper > 0.f)
		{
			const FQuat Want = Out[Pelvis].GetRotation().Inverse() * CombatPose.Pose[Pelvis].GetRotation() * CombatPose.Pose[S1].GetRotation();
			Out[S1].SetRotation(FQuat::Slerp(Out[S1].GetRotation(), Want.GetNormalized(), WUpper).GetNormalized());
		}
	}

	// Agachado: pernas e altura do quadril da animacao agachada; a rotacao do quadril continua a da arma (a mira nao muda).
	if (Data.CrouchWeight > 0.01f && Data.CrouchIdle)
	{
		FPoseContext CrouchPose(this);
		SamplePose(Data.CrouchIdle, Data.CrouchIdleTime, CrouchPose);
		if (Data.LocoWeight > 0.01f)
		{
			FPoseContext Walk(this);
			float Acc = 0.f;
			for (int32 i = 0; i < 4; ++i)
			{
				const float W = Data.CrouchW[i];
				if (W < 0.01f || !Data.CrouchWalk[i]) continue;
				if (Acc <= 0.f)
				{
					SamplePose(Data.CrouchWalk[i], Data.CrouchTime, Walk);
					Acc = W;
					continue;
				}
				FPoseContext P(this);
				SamplePose(Data.CrouchWalk[i], Data.CrouchTime, P);
				Acc += W;
				LerpPose(Walk.Pose, P.Pose, W / Acc);
			}
			if (Acc > 0.f)
			{
				LerpPose(CrouchPose.Pose, Walk.Pose, Data.LocoWeight);
			}
		}
		for (FCompactPoseBoneIndex I : Out.ForEachBoneIndex())
		{
			if (UpperMask[I.GetInt()])
			{
				continue;
			}
			FTransform C = CrouchPose.Pose[I];
			if (I == Pelvis)
			{
				C.SetRotation(Out[I].GetRotation());
			}
			FTransform R;
			R.Blend(Out[I], C, FMath::Min(Data.CrouchWeight, 1.f));
			Out[I] = R;
		}
	}
	// Pulo: so as pernas e o quadril (o tronco segue o combate).
	if (Data.JumpWeight > 0.01f && Data.Jump)
	{
		FPoseContext JP(this);
		SamplePose(Data.Jump, Data.JumpTime, JP);
		for (FCompactPoseBoneIndex I : Out.ForEachBoneIndex())
		{
			if (UpperMask[I.GetInt()]) continue;
			FTransform R;
			R.Blend(Out[I], JP.Pose[I], FMath::Min(Data.JumpWeight, 1.f));
			Out[I] = R;
		}
	}
	Out.NormalizeRotations();

	// Torcao na cintura (mira) + balanco do passo: os ombros giram contra o quadril, o tronco balanca de lado e desce a cada
	// passo, a cabeca fica estavel. Antes o tronco ficava parado em cima das pernas andando (o ar de robo).
	{
		auto Idx = [&](const TCHAR* Name) { return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(RefSk.FindBoneIndex(Name))); };
		const FCompactPoseBoneIndex S1 = Idx(TEXT("spine_01")), S2 = Idx(TEXT("spine_02")), Neck = Idx(TEXT("neck_01"));
		auto RotateCS = [&](FCompactPoseBoneIndex Bone, const FQuat& Q)
		{
			if (Bone.GetInt() == INDEX_NONE) return;
			FCSPose<FCompactPose> CS;
			CS.InitPose(Out);
			const FTransform BoneCS = CS.GetComponentSpaceTransform(Bone);
			const FTransform ParentCS = CS.GetComponentSpaceTransform(Out.GetParentBoneIndex(Bone));
			FTransform NewCS = BoneCS;
			NewCS.SetRotation(Q * BoneCS.GetRotation());
			Out[Bone] = NewCS.GetRelativeTransform(ParentCS);
		};
		const float K = Data.SwayWeight;
		const float Ph = 2.f * PI * Data.WalkPhase01;
		const float SwayYaw = 5.f * K * FMath::Sin(Ph);              // ombros contra o quadril (um ciclo = 2 passos)
		const float Roll = 2.f * K * FMath::Sin(Ph + 0.5f * PI);      // tronco pende para o pe que apoia
		const float Bob = 1.3f * K * FMath::Sin(2.f * Ph);            // inclina um pouco a cada passo
		const float Yaw = Data.AimYaw + SwayYaw;
		// Espaco do componente: frente do soldado = +Y, cima = +Z (a malha e girada -90 graus no personagem).
		if (FMath::Abs(Yaw) > 0.05f) RotateCS(S1, FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)));
		if (K > 0.01f)
		{
			RotateCS(S2, FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(Roll)) * FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(Bob)));
			RotateCS(Neck, FQuat(FVector::UpVector, FMath::DegreesToRadians(-0.7f * SwayYaw)) * FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-0.6f * Roll)));
		}
	}

	// Ossos das armas longas (mosquete e pistola) sao filhos da raiz, nao do corpo: seguem o PEITO (spine_03) como as maos.
	// Assim andar, agachar, torcer na cintura e o balanco do passo nao tiram a arma das maos.
	{
		const FCompactPoseBoneIndex S3 = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(RefSk.FindBoneIndex(TEXT("spine_03"))));
		if (S3.GetInt() != INDEX_NONE)
		{
			FCSPose<FCompactPose> CombatCS;
			CombatCS.InitPose(CombatPose.Pose);
			FCSPose<FCompactPose> FinalCS;
			FinalCS.InitPose(Out);
			const FTransform Delta = CombatCS.GetComponentSpaceTransform(S3).Inverse() * FinalCS.GetComponentSpaceTransform(S3);
			for (const TCHAR* Name : { TEXT("arma"), TEXT("pistola") })
			{
				const int32 MeshIdx = RefSk.FindBoneIndex(Name);
				if (MeshIdx == INDEX_NONE) continue;
				const FCompactPoseBoneIndex Bn = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIdx));
				if (Bn.GetInt() == INDEX_NONE) continue;
				const FTransform NewCS = CombatCS.GetComponentSpaceTransform(Bn) * Delta;
				Out[Bn] = NewCS.GetRelativeTransform(FinalCS.GetComponentSpaceTransform(Out.GetParentBoneIndex(Bn)));
			}
		}
	}
	ApplyTwistBones(Out);
	return true;
}

// Ossos de torcao do braco e do antebraco (2026-11-30). Como na referencia, as animacoes nao mexem neles: o giro sai da
// pose final. Antebraco: 70% do giro da mao em volta do eixo do antebraco (a pele do antebraco gira junto e o pulso nao
// estrangula). Braco: -50% do giro do proprio braco em volta do eixo (segura a pele do ombro). Mesma conta da previa do
// Blender (Modelos/animacoes/ossos_novos.py, aplicar_torcao).
void FEAWAnimProxy::ApplyTwistBones(FCompactPose& Out)
{
	const FBoneContainer& Bones = Out.GetBoneContainer();
	const FReferenceSkeleton& RefSk = Bones.GetReferenceSkeleton();
	if (!bTwistInit)
	{
		bTwistInit = true;
		static const TCHAR* Names[4][3] = {
			{ TEXT("lowerarm_twist_l"), TEXT("hand_l"), TEXT("hand_l") },
			{ TEXT("lowerarm_twist_r"), TEXT("hand_r"), TEXT("hand_r") },
			{ TEXT("upperarm_twist_l"), TEXT("upperarm_l"), TEXT("lowerarm_l") },
			{ TEXT("upperarm_twist_r"), TEXT("upperarm_r"), TEXT("lowerarm_r") } };
		for (int32 i = 0; i < 4; ++i)
		{
			for (int32 k = 0; k < 3; ++k)
			{
				TwistMesh[i][k] = RefSk.FindBoneIndex(Names[i][k]);
			}
		}
	}
	const TArray<FTransform>& RefPose = RefSk.GetRefBonePose();
	auto TwistAngle = [](const FQuat& Q, const FVector& Axis)   // giro de Q em volta de Axis (graus, -180..180)
	{
		const float Proj = FVector(Q.X, Q.Y, Q.Z) | Axis;
		return FMath::RadiansToDegrees(FMath::UnwindRadians(2.f * FMath::Atan2(Proj, Q.W)));
	};
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 TwM = TwistMesh[i][0], SrcM = TwistMesh[i][1], ChildM = TwistMesh[i][2];
		if (TwM == INDEX_NONE || SrcM == INDEX_NONE || ChildM == INDEX_NONE)
		{
			continue;
		}
		const FCompactPoseBoneIndex Tw = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(TwM));
		const FCompactPoseBoneIndex Src = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SrcM));
		if (Tw.GetInt() == INDEX_NONE || Src.GetInt() == INDEX_NONE)
		{
			continue;   // LOD sem o osso
		}
		const bool bForearm = i < 2;
		float Angle;
		FVector Axis;   // eixo do osso medido, no espaco do pai do osso de torcao
		if (bForearm)
		{
			// Mao no espaco do antebraco: D = Local * Ref^-1; eixo = do cotovelo ao pulso (posicao de repouso da mao).
			Axis = RefPose[SrcM].GetTranslation().GetSafeNormal();
			const FQuat D = Out[Src].GetRotation() * RefPose[SrcM].GetRotation().Inverse();
			Angle = TwistAngle(D.GetNormalized(), Axis);
		}
		else
		{
			// Braco no proprio espaco de repouso: D = Ref^-1 * Local; eixo = do ombro ao cotovelo.
			Axis = RefPose[ChildM].GetTranslation().GetSafeNormal();
			const FQuat D = RefPose[SrcM].GetRotation().Inverse() * Out[Src].GetRotation();
			Angle = TwistAngle(D.GetNormalized(), Axis);
		}
		// Continuidade perto de +-180: segue o angulo anterior e so volta ao intervalo depois de 40 graus a mais.
		Angle = TwistPrev[i] + FMath::UnwindDegrees(Angle - TwistPrev[i]);
		if (Angle > 220.f) Angle -= 360.f;
		if (Angle < -220.f) Angle += 360.f;
		TwistPrev[i] = Angle;
		const float Frac = bForearm ? 0.70f : -0.50f;
		const FQuat Spin(Axis, FMath::DegreesToRadians(Frac * Angle));
		FTransform T = Out[Tw];
		T.SetRotation((Spin * RefPose[TwM].GetRotation()).GetNormalized());
		T.SetTranslation(RefPose[TwM].GetTranslation());
		Out[Tw] = T;
	}
}
