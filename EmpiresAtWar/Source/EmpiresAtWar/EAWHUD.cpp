#include "EAWHUD.h"
#include "EAWCharacter.h"
#include "Effects/EAWBloodFX.h"
#include "Combat/MeleeCombatComponent.h"
#include "Combat/WoundComponent.h"
#include "Weapons/EAWDroppedWeapon.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"

void AEAWHUD::DrawHUD()
{
	Super::DrawHUD();
	const AEAWCharacter* Soldier = PlayerOwner ? Cast<AEAWCharacter>(PlayerOwner->GetPawn()) : nullptr;
	if (!Soldier || !Canvas)
	{
		return;
	}
	const float W = Canvas->SizeX, H = Canvas->SizeY;

	// Vida: anel pequeno no meio da tela (pedido do usuario), com a logica de vida da referencia (UWoundComponent).
	// O vigor nao aparece (fica escondido). Cheio: anel apagado; ferido: o arco vermelho mostra o que resta.
	if (const UWoundComponent* Wn = Soldier->GetWounds())
	{
		const float F = FMath::Clamp(Wn->GetHealthFraction(), 0.f, 1.f);
		const bool bFull = F >= 0.999f;
		const FVector2D C(W * 0.5f, H * 0.5f);
		const float R = FMath::Max(14.f, H * 0.026f);
		const int32 Segs = 48;
		const float Thick = FMath::Max(2.f, H * 0.0035f);
		for (int32 i = 0; i < Segs; ++i)
		{
			// comeca em cima e anda no sentido do relogio
			const float A0 = -PI * 0.5f + 2.f * PI * i / Segs, A1 = -PI * 0.5f + 2.f * PI * (i + 1) / Segs;
			const bool bFilled = (float)(i + 1) / Segs <= F + 0.0001f;
			const FLinearColor Col = bFull ? FLinearColor(1.f, 1.f, 1.f, 0.10f)
				: bFilled ? FLinearColor(0.85f, 0.08f, 0.06f, 0.85f) : FLinearColor(0.f, 0.f, 0.f, 0.35f);
			DrawLine(C.X + R * FMath::Cos(A0), C.Y + R * FMath::Sin(A0), C.X + R * FMath::Cos(A1), C.Y + R * FMath::Sin(A1), Col, Thick);
		}
	}

	// Tela vermelha ao levar dano.
	const float Flash = AEAWBloodFX::IsGoreEnabled() ? Soldier->GetDamageFlash() : 0.f;
	if (Flash > 0.01f)
	{
		// Borda mais forte que o centro: quatro faixas + um veu leve na tela toda.
		const FLinearColor Veil(0.55f, 0.f, 0.f, 0.22f * Flash);
		const FLinearColor Edge(0.45f, 0.f, 0.f, 0.45f * Flash);
		DrawRect(Veil, 0.f, 0.f, W, H);
		const float B = 0.12f * FMath::Min(W, H);
		DrawRect(Edge, 0.f, 0.f, W, B);
		DrawRect(Edge, 0.f, H - B, W, B);
		DrawRect(Edge, 0.f, B, B, H - 2.f * B);
		DrawRect(Edge, W - B, B, B, H - 2.f * B);
	}

	// Fase 1 (2026-11-30): sangue e pedacos grudados na tela por 3 s (cabeca/tronco explodindo perto). Respingos com o atlas
	// das manchas de sangue; os pedacos escorrem devagar; tudo some no ultimo 0,7 s.
	if (AEAWBloodFX::IsGoreEnabled() && Soldier->GetScreenSplats().Num() > 0 && Soldier->GetScreenGoreAge() < AEAWCharacter::ScreenGoreLife)
	{
		static UTexture2D* SplatTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Efeitos/T_Sangue_Mancha.T_Sangue_Mancha"));
		const float Age = Soldier->GetScreenGoreAge();
		const float Fade = FMath::Clamp((AEAWCharacter::ScreenGoreLife - Age) / 0.7f, 0.f, 1.f);
		if (SplatTex)
		{
			// escorridos primeiro (ficam por baixo dos respingos): o respingo esticado na vertical vira o fio, com a gota mais
			// grossa na ponta; o fio cresce rapido e freia ate o comprimento maximo
			for (const FEAWScreenSplat& Sp : Soldier->GetScreenSplats())
			{
				if (Sp.DripSpeed <= 0.f) continue;
				const float T = FMath::Min(1.f, Age * Sp.DripSpeed / FMath::Max(0.01f, Sp.DripMax));
				const float Len = Sp.DripMax * (1.f - FMath::Square(1.f - T)) * H;
				if (Len < 2.f) continue;
				const float Wd = Sp.DripW * H;
				const float X0 = Sp.Pos.X * W - Wd * 0.5f, Y0 = (Sp.Pos.Y + Sp.Slide * Age) * H;
				FLinearColor C = Sp.Color; C.A *= Fade * 0.95f;
				DrawTexture(SplatTex, X0, Y0, Wd, Len, (Sp.Tile % 2) * 0.5f + 0.2f, (Sp.Tile / 2) * 0.5f + 0.05f, 0.1f, 0.4f, C, BLEND_Translucent);
				const float G = Wd * 2.2f;   // gota na ponta
				DrawTexture(SplatTex, Sp.Pos.X * W - G * 0.5f, Y0 + Len - G * 0.5f, G, G * 1.2f, (Sp.Tile % 2) * 0.5f + 0.15f, (Sp.Tile / 2) * 0.5f + 0.15f, 0.2f, 0.2f, C, BLEND_Translucent);
			}
			for (const FEAWScreenSplat& Sp : Soldier->GetScreenSplats())
			{
				const float Sz = Sp.Size * H;
				const float X = Sp.Pos.X * W - Sz * 0.5f, Y = (Sp.Pos.Y + Sp.Slide * Age) * H - Sz * 0.5f;
				FLinearColor C = Sp.Color; C.A *= Fade;
				DrawTexture(SplatTex, X, Y, Sz, Sz, (Sp.Tile % 2) * 0.5f, (Sp.Tile / 2) * 0.5f, 0.5f, 0.5f, C, BLEND_Translucent, 1.f, false, Sp.Rot, FVector2D(0.5f, 0.5f));
			}
		}
	}

	// Golpe especial: barra de carga (segurar o ataque com W por 3 s); cheia = solta com W.
	if (Soldier->GetCombat() && Soldier->GetCombat()->IsCharging())
	{
		const float P = Soldier->GetCombat()->GetChargeAlpha();
		const float BarW = 260.f, BarX = W * 0.5f - BarW * 0.5f, BarY = H * 0.62f;
		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		const FString Label = P >= 1.f ? TEXT("GOLPE ESPECIAL - W para soltar") : TEXT("Golpe especial...");
		float TW = 0.f, TH = 0.f;
		GetTextSize(Label, TW, TH, Font, 1.f);
		DrawText(Label, P >= 1.f ? FLinearColor(1.f, 0.35f, 0.25f) : FLinearColor(1.f, 0.92f, 0.7f), W * 0.5f - TW * 0.5f, BarY - TH - 4.f, Font, 1.f);
		DrawRect(FLinearColor(0.1f, 0.1f, 0.1f, 0.85f), BarX, BarY, BarW, 9.f);
		DrawRect(P >= 1.f ? FLinearColor(0.9f, 0.15f, 0.1f, 1.f) : FLinearColor(0.95f, 0.75f, 0.3f, 1.f), BarX + 1.f, BarY + 1.f, (BarW - 2.f) * P, 7.f);
	}

	// Golpe especial em recarga: tempo que falta (so com arma branca ou baioneta).
	if (UMeleeCombatComponent* C = Soldier->GetCombat())
	{
		const float Left = C->GetSpecialCooldownLeft();
		if (Left > 0.f && Soldier->IsMeleeMode())
		{
			UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
			const FString Label = FString::Printf(TEXT("Golpe especial: %d s"), FMath::CeilToInt(Left));
			float TW = 0.f, TH = 0.f;
			GetTextSize(Label, TW, TH, Font, 1.f);
			DrawText(Label, FLinearColor(0.85f, 0.85f, 0.85f, 0.9f), W * 0.5f - TW * 0.5f, H * 0.70f, Font, 1.f);
		}
	}

	// Combo: mostra em que golpe da sequencia esta.
	if (UMeleeCombatComponent* C = Soldier->GetCombat())
	{
		const EMeleeState S = C->GetState();
		if (!C->IsCharging() && C->GetComboStep() > 0 && (S == EMeleeState::Windup || S == EMeleeState::Release))
		{
			UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
			const FString Label = FString::Printf(TEXT("Combo %d"), C->GetComboStep() + 1);   // sequencia como a referencia (ate 10)
			float TW = 0.f, TH = 0.f;
			GetTextSize(Label, TW, TH, Font, 1.2f);
			DrawText(Label, FLinearColor(1.f, 0.92f, 0.7f),
				W * 0.5f - TW * 0.5f, H * 0.66f, Font, 1.2f);
		}
	}

	// Arma no chao: aviso no centro e barra de progresso (segurar F por 3 s).
	if (const AEAWDroppedWeapon* Target = Soldier->GetPickupTarget())
	{
		const EEAWWeapon New = Target->GetWeapon();
		const EEAWWeapon Old = AEAWCharacter::IsFirearmWeapon(New) ? Soldier->GetPrimaryWeapon() : Soldier->GetSecondaryWeapon();
		FString Line = FString::Printf(TEXT("Segure [F] para pegar: %s"), *AEAWDroppedWeapon::WeaponName(New).ToString());
		if (New == EEAWWeapon::Mosquete)
		{
			Line += Target->IsLoaded() ? TEXT(" (carregado)") : TEXT(" (descarregado)");
		}
		const FString Sub = FString::Printf(TEXT("larga: %s"), *AEAWDroppedWeapon::WeaponName(Old).ToString());
		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		float TW = 0.f, TH = 0.f, SW = 0.f, SH = 0.f;
		GetTextSize(Line, TW, TH, Font, 1.f);
		GetTextSize(Sub, SW, SH, Font, 0.85f);
		const float Y = H * 0.58f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), W * 0.5f - TW * 0.5f - 12.f, Y - 6.f, TW + 24.f, TH + SH + 34.f);
		DrawText(Line, FLinearColor(1.f, 0.92f, 0.7f), W * 0.5f - TW * 0.5f, Y, Font, 1.f);
		DrawText(Sub, FLinearColor(0.8f, 0.8f, 0.8f), W * 0.5f - SW * 0.5f, Y + TH + 2.f, Font, 0.85f);
		const float BarW = FMath::Max(220.f, TW), BarX = W * 0.5f - BarW * 0.5f, BarY = Y + TH + SH + 10.f;
		DrawRect(FLinearColor(0.1f, 0.1f, 0.1f, 0.85f), BarX, BarY, BarW, 9.f);
		const float P = Soldier->GetPickupProgress();
		if (P > 0.f)
		{
			DrawRect(FLinearColor(0.95f, 0.75f, 0.3f, 1.f), BarX + 1.f, BarY + 1.f, (BarW - 2.f) * P, 7.f);
		}
	}
}
