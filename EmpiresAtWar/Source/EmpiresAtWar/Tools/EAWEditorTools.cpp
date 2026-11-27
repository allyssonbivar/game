#include "Tools/EAWEditorTools.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"

#if WITH_EDITOR
#include "PhysicsAssetUtils.h"
#endif

namespace
{
	/** Osso que recebe um corpo fisico: capsula do osso ate Toward (ou Extra cm na mesma direcao, se nao houver). */
	struct FEAWBodyDef
	{
		const TCHAR* Bone;
		const TCHAR* Toward;
		float Radius;
		float Extra;
	};

	// Medidas para o Y Bot (cm). O gerador automatico da Unreal so criava 4 corpos neste modelo (bug #41).
	const FEAWBodyDef GBodies[] = {
		{ TEXT("pelvis"),     TEXT("spine_01"),   14.f, 0.f },
		{ TEXT("spine_01"),   TEXT("spine_02"),   13.f, 0.f },
		{ TEXT("spine_02"),   TEXT("spine_03"),   14.f, 0.f },
		{ TEXT("spine_03"),   TEXT("neck_01"),    15.f, 0.f },
		{ TEXT("neck_01"),    TEXT("head"),        6.f, 0.f },
		{ TEXT("head"),       nullptr,             10.f, 18.f },
		{ TEXT("upperarm_l"), TEXT("lowerarm_l"),  6.f, 0.f },
		{ TEXT("lowerarm_l"), TEXT("hand_l"),      5.f, 0.f },
		{ TEXT("hand_l"),     nullptr,             4.f, 12.f },
		{ TEXT("upperarm_r"), TEXT("lowerarm_r"),  6.f, 0.f },
		{ TEXT("lowerarm_r"), TEXT("hand_r"),      5.f, 0.f },
		{ TEXT("hand_r"),     nullptr,             4.f, 12.f },
		{ TEXT("thigh_l"),    TEXT("calf_l"),      8.f, 0.f },
		{ TEXT("calf_l"),     TEXT("foot_l"),      6.f, 0.f },
		{ TEXT("foot_l"),     TEXT("ball_l"),      5.f, 0.f },
		{ TEXT("thigh_r"),    TEXT("calf_r"),      8.f, 0.f },
		{ TEXT("calf_r"),     TEXT("foot_r"),      6.f, 0.f },
		{ TEXT("foot_r"),     TEXT("ball_r"),      5.f, 0.f },
	};

	FTransform ComponentRefPose(const FReferenceSkeleton& Ref, int32 Index)
	{
		FTransform T = FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			T = T * Ref.GetRefBonePose()[Index];
			Index = Ref.GetParentIndex(Index);
		}
		return T;
	}
}

FString UEAWEditorTools::RebuildPhysicsAsset(USkeletalMesh* Mesh, float MinBoneSize)
{
#if WITH_EDITOR
	if (!Mesh || !Mesh->GetPhysicsAsset())
	{
		return TEXT("ERRO: malha sem PhysicsAsset");
	}
	UPhysicsAsset* PA = Mesh->GetPhysicsAsset();
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();

	// Limpa o que a importacao criou.
	while (PA->ConstraintSetup.Num() > 0)
	{
		FPhysicsAssetUtils::DestroyConstraint(PA, PA->ConstraintSetup.Num() - 1);
	}
	while (PA->SkeletalBodySetups.Num() > 0)
	{
		FPhysicsAssetUtils::DestroyBody(PA, PA->SkeletalBodySetups.Num() - 1);
	}
	PA->CollisionDisableTable.Empty();

	FPhysAssetCreateParams Params;
	FString Out;
	// 1) Corpos: uma capsula por osso, alinhada do osso ate o filho.
	for (const FEAWBodyDef& Def : GBodies)
	{
		const int32 Bi = Ref.FindBoneIndex(Def.Bone);
		if (Bi == INDEX_NONE)
		{
			Out += FString::Printf(TEXT(" [sem osso %s]"), Def.Bone);
			continue;
		}
		const FTransform BoneTM = ComponentRefPose(Ref, Bi);
		// A pose de referencia pode ter escala (FBX em metros com raiz x100): medidas em cm viram unidades do osso.
		const float S = FMath::Max(KINDA_SMALL_NUMBER, BoneTM.GetMaximumAxisScale());
		FVector LocalDir;
		float Len;
		const int32 Ti = Def.Toward ? Ref.FindBoneIndex(Def.Toward) : INDEX_NONE;
		if (Ti != INDEX_NONE)
		{
			const FVector D = BoneTM.InverseTransformPosition(ComponentRefPose(Ref, Ti).GetLocation());
			Len = D.Size();
			LocalDir = D.GetSafeNormal();
		}
		else
		{
			// Sem filho de referencia: segue a direcao do pai ate este osso.
			const int32 Pi = Ref.GetParentIndex(Bi);
			const FVector D = BoneTM.InverseTransformVectorNoScale(BoneTM.GetLocation() - ComponentRefPose(Ref, Pi).GetLocation());
			Len = Def.Extra / S;
			LocalDir = D.GetSafeNormal();
		}
		const int32 BodyIndex = FPhysicsAssetUtils::CreateNewBody(PA, Def.Bone, Params);
		UBodySetup* BS = PA->SkeletalBodySetups[BodyIndex];
		BS->AggGeom.EmptyElements();
		FKSphylElem Capsule;
		Capsule.Radius = Def.Radius / S;
		Capsule.Length = FMath::Max(1.f / S, Len - Def.Radius / S);
		Capsule.Center = LocalDir * Len * 0.5f;
		Capsule.Rotation = FRotationMatrix::MakeFromZ(LocalDir).Rotator();
		BS->AggGeom.SphylElems.Add(Capsule);
		BS->InvalidatePhysicsData();
		BS->CreatePhysicsMeshes();
		Out += FString::Printf(TEXT(" %s(%.1fcm s=%.2f)"), Def.Bone, Len * S, S);
	}

	// 2) Juntas: cada corpo preso ao corpo-pai mais proximo (igual ao gerador da Unreal), com limites.
	for (int32 BodyIndex = 0; BodyIndex < PA->SkeletalBodySetups.Num(); ++BodyIndex)
	{
		const FName BoneName = PA->SkeletalBodySetups[BodyIndex]->BoneName;
		int32 Index = Ref.FindBoneIndex(BoneName);
		FTransform RelTM = FTransform::Identity;
		int32 ParentBody = INDEX_NONE;
		FName ParentName;
		while (true)
		{
			RelTM = RelTM * Ref.GetRefBonePose()[Index];
			Index = Ref.GetParentIndex(Index);
			if (Index == INDEX_NONE)
			{
				break;
			}
			ParentName = Ref.GetBoneName(Index);
			ParentBody = PA->FindBodyIndex(ParentName);
			if (ParentBody != INDEX_NONE)
			{
				break;
			}
		}
		if (ParentBody == INDEX_NONE)
		{
			continue;   // raiz (pelve)
		}
		const int32 Ci = FPhysicsAssetUtils::CreateNewConstraint(PA, BoneName);
		UPhysicsConstraintTemplate* CS = PA->ConstraintSetup[Ci];
		FConstraintInstance& CI = CS->DefaultInstance;
		CI.ConstraintBone1 = BoneName;
		CI.Pos1 = FVector::ZeroVector;
		CI.PriAxis1 = FVector(1, 0, 0);
		CI.SecAxis1 = FVector(0, 1, 0);
		CI.ConstraintBone2 = ParentName;
		CI.Pos2 = RelTM.GetLocation();
		CI.PriAxis2 = RelTM.GetUnitAxis(EAxis::X);
		CI.SecAxis2 = RelTM.GetUnitAxis(EAxis::Y);

		const FString Child = BoneName.ToString();
		float S1 = 40.f, S2 = 40.f, Tw = 30.f;           // ombro/quadril
		if (Child.StartsWith(TEXT("lowerarm")) || Child.StartsWith(TEXT("calf"))) { S1 = 70.f; S2 = 5.f; Tw = 10.f; }   // cotovelo/joelho
		else if (Child.StartsWith(TEXT("spine")) || Child.StartsWith(TEXT("neck")) || Child.StartsWith(TEXT("head"))) { S1 = 25.f; S2 = 25.f; Tw = 20.f; }
		else if (Child.StartsWith(TEXT("hand")) || Child.StartsWith(TEXT("foot"))) { S1 = 35.f; S2 = 25.f; Tw = 15.f; }
		CI.SetAngularSwing1Limit(ACM_Limited, S1);
		CI.SetAngularSwing2Limit(ACM_Limited, S2);
		CI.SetAngularTwistLimit(ACM_Limited, Tw);
		CS->SetDefaultProfile(CI);
		PA->DisableCollision(BodyIndex, ParentBody);
	}
	// Bracos/coxas nao colidem com o tronco (capsulas encostadas tremiam).
	const TCHAR* Pairs[][2] = { { TEXT("upperarm_l"), TEXT("spine_02") }, { TEXT("upperarm_r"), TEXT("spine_02") },
		{ TEXT("thigh_l"), TEXT("spine_01") }, { TEXT("thigh_r"), TEXT("spine_01") }, { TEXT("thigh_l"), TEXT("thigh_r") } };
	for (const auto& P : Pairs)
	{
		const int32 A = PA->FindBodyIndex(P[0]);
		const int32 B = PA->FindBodyIndex(P[1]);
		if (A != INDEX_NONE && B != INDEX_NONE)
		{
			PA->DisableCollision(A, B);
		}
	}
	PA->UpdateBodySetupIndexMap();
	PA->UpdateBoundsBodiesArray();
	PA->MarkPackageDirty();
	return FString::Printf(TEXT("corpos=%d juntas=%d:"), PA->SkeletalBodySetups.Num(), PA->ConstraintSetup.Num()) + Out;
#else
	return TEXT("so no editor");
#endif
}

// ---------------------------------------------------------------------------------------------------------------------
// Mapa de teste com terreno e grama (2026-11-26). Tudo feito do zero; texturas so do Starter Content da Epic.
// ---------------------------------------------------------------------------------------------------------------------
#include "LandscapeGrassType.h"
#if WITH_EDITOR
#include "Editor.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "AssetRegistryModule.h"
#include "Engine/Texture.h"
#include "Materials/Material.h"
#include "Materials/MaterialFunctionInterface.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionClamp.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionMaterialFunctionCall.h"
#include "Materials/MaterialExpressionFunctionInput.h"
#include "Materials/MaterialExpressionLandscapeGrassOutput.h"
#include "ShaderCompiler.h"
#include "EngineUtils.h"

namespace
{
	template <class T>
	T* EAWExpr(UMaterial* M, int32 X, int32 Y)
	{
		T* E = NewObject<T>(M);
		M->Expressions.Add(E);
		E->MaterialExpressionEditorX = X;
		E->MaterialExpressionEditorY = Y;
		return E;
	}

	template <class T>
	T* EAWNewAsset(const FString& Caminho)
	{
		UPackage* Pkg = CreatePackage(*Caminho);
		Pkg->FullyLoad();
		T* A = NewObject<T>(Pkg, *FPackageName::GetShortName(Caminho), RF_Public | RF_Standalone | RF_Transactional);
		FAssetRegistryModule::AssetCreated(A);
		Pkg->MarkPackageDirty();
		return A;
	}

	UMaterialExpression* EAWConst(UMaterial* M, float V, int32 X, int32 Y)
	{
		UMaterialExpressionConstant* C = EAWExpr<UMaterialExpressionConstant>(M, X, Y);
		C->R = V;
		return C;
	}

	UMaterialExpression* EAWColor(UMaterial* M, const FLinearColor& V, int32 X, int32 Y)
	{
		UMaterialExpressionConstant3Vector* C = EAWExpr<UMaterialExpressionConstant3Vector>(M, X, Y);
		C->Constant = V;
		return C;
	}

	UMaterialExpression* EAWLerp(UMaterial* M, UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Alpha, int32 AlphaOut, int32 X, int32 Y)
	{
		UMaterialExpressionLinearInterpolate* L = EAWExpr<UMaterialExpressionLinearInterpolate>(M, X, Y);
		L->A.Expression = A;
		L->B.Expression = B;
		L->Alpha.Connect(AlphaOut, Alpha);
		return L;
	}

	UMaterialExpression* EAWMul(UMaterial* M, UMaterialExpression* A, int32 AOut, UMaterialExpression* B, float ConstB, int32 X, int32 Y)
	{
		UMaterialExpressionMultiply* E = EAWExpr<UMaterialExpressionMultiply>(M, X, Y);
		E->A.Connect(AOut, A);
		if (B) { E->B.Expression = B; } else { E->ConstB = ConstB; }
		return E;
	}

	UMaterialExpressionTextureSample* EAWTex(UMaterial* M, const TCHAR* Path, UMaterialExpression* UV, bool bNormal, int32 X, int32 Y)
	{
		UMaterialExpressionTextureSample* T = EAWExpr<UMaterialExpressionTextureSample>(M, X, Y);
		T->Texture = LoadObject<UTexture>(nullptr, Path);
		T->SamplerType = T->Texture ? UMaterialExpressionTextureBase::GetSamplerTypeForTexture(T->Texture) : SAMPLERTYPE_Color;
		T->Coordinates.Expression = UV;
		return T;
	}
}
#endif

UMaterial* UEAWEditorTools::CriarMaterialGrama(const FString& Caminho)
{
#if WITH_EDITOR
	UMaterial* M = EAWNewAsset<UMaterial>(Caminho);
	M->TwoSided = true;
	M->SetShadingModel(MSM_TwoSidedFoliage);
	M->bUsedWithInstancedStaticMeshes = true;

	// U = altura na folha (0 base, 1 ponta).
	UMaterialExpressionTextureCoordinate* TC = EAWExpr<UMaterialExpressionTextureCoordinate>(M, -1400, 0);
	UMaterialExpressionComponentMask* U = EAWExpr<UMaterialExpressionComponentMask>(M, -1200, 0);
	U->Input.Expression = TC; U->R = 1; U->G = 0; U->B = 0; U->A = 0;
	// PerInstanceRandom nao e exportado pela engine: cria pela classe.
	UMaterialExpression* Rnd = NewObject<UMaterialExpression>(M, FindObject<UClass>(ANY_PACKAGE, TEXT("MaterialExpressionPerInstanceRandom")));
	M->Expressions.Add(Rnd);
	Rnd->MaterialExpressionEditorX = -1200; Rnd->MaterialExpressionEditorY = 300;

	UMaterialExpression* Cor = EAWLerp(M, EAWColor(M, FLinearColor(0.035f, 0.075f, 0.012f), -1000, -200),
		EAWColor(M, FLinearColor(0.22f, 0.33f, 0.06f), -1000, -100), U, 0, -800, -150);
	// Alguns tufos mais secos (palha) e brilho diferente por tufo.
	UMaterialExpressionPower* Seco = EAWExpr<UMaterialExpressionPower>(M, -1000, 300);
	Seco->Base.Expression = Rnd; Seco->ConstExponent = 3.f;
	UMaterialExpression* CorSeca = EAWLerp(M, Cor, EAWColor(M, FLinearColor(0.38f, 0.32f, 0.11f), -800, 100),
		EAWMul(M, Seco, 0, nullptr, 0.65f, -800, 300), 0, -600, 0);
	UMaterialExpression* Brilho = EAWLerp(M, EAWConst(M, 0.75f, -800, 450), EAWConst(M, 1.2f, -800, 520), Rnd, 0, -600, 450);
	UMaterialExpression* Base = EAWMul(M, CorSeca, 0, Brilho, 0.f, -400, 0);

	M->BaseColor.Expression = Base;
	M->SubsurfaceColor.Expression = EAWMul(M, Base, 0, nullptr, 1.4f, -200, 200);
	M->Roughness.Expression = EAWConst(M, 0.8f, -200, 300);
	M->Specular.Expression = EAWConst(M, 0.1f, -200, 360);
	// Normal "para cima" em espaco de mundo: a folha recebe a mesma luz do chao (sem o cinza-azulado do ceu refletido).
	M->bTangentSpaceNormal = false;
	M->Normal.Expression = EAWColor(M, FLinearColor(0.f, 0.f, 1.f), -200, 420);
	M->AmbientOcclusion.Expression = EAWLerp(M, EAWConst(M, 0.5f, -400, 500), EAWConst(M, 1.f, -400, 560), U, 0, -200, 500);

	// Vento: funcao da propria engine (SimpleGrassWind), peso = altura na folha.
	if (UMaterialFunctionInterface* Vento = LoadObject<UMaterialFunctionInterface>(nullptr,
		TEXT("/Engine/Functions/Engine_MaterialFunctions01/WorldPositionOffset/SimpleGrassWind.SimpleGrassWind")))
	{
		UMaterialExpressionMaterialFunctionCall* F = EAWExpr<UMaterialExpressionMaterialFunctionCall>(M, -400, 700);
		F->SetMaterialFunction(Vento);
		for (FFunctionExpressionInput& In : F->FunctionInputs)
		{
			const FString N = In.ExpressionInput ? In.ExpressionInput->InputName.ToString() : FString();
			if (N.Contains(TEXT("Intensity"))) { In.Input.Expression = EAWConst(M, 0.35f, -600, 650); }
			else if (N.Contains(TEXT("Weight"))) { In.Input.Expression = U; }
			else if (N.Contains(TEXT("Speed"))) { In.Input.Expression = EAWConst(M, 0.6f, -600, 750); }
			else if (N.Contains(TEXT("AdditionalWPO"))) { In.Input.Expression = EAWColor(M, FLinearColor::Black, -600, 850); }
		}
		// Entradas que sobraram (ex.: AdditionalWPO) recebem zero, senao o material nao compila.
		for (FFunctionExpressionInput& In : F->FunctionInputs)
		{
			if (!In.Input.Expression) { In.Input.Expression = EAWColor(M, FLinearColor::Black, -600, 850); }
		}
		M->WorldPositionOffset.Expression = F;
	}

	M->PostEditChange();
	return M;
#else
	return nullptr;
#endif
}

ULandscapeGrassType* UEAWEditorTools::CriarTipoGrama(const FString& Caminho, UStaticMesh* Malha, UMaterialInterface* Material, float Densidade, int32 Inicio, int32 Fim)
{
#if WITH_EDITOR
	ULandscapeGrassType* G = EAWNewAsset<ULandscapeGrassType>(Caminho);
	FGrassVariety V;
	V.GrassMesh = Malha;
	if (Material) { V.OverrideMaterials.Add(Material); }
	V.GrassDensity = Densidade;
	V.StartCullDistance = Inicio;
	V.EndCullDistance = Fim;
	V.bUseGrid = true;
	V.PlacementJitter = 1.f;
	V.Scaling = EGrassScaling::Uniform;
	V.ScaleX = FFloatInterval(0.7f, 1.3f);
	V.RandomRotation = true;
	V.AlignToSurface = true;
	V.bCastDynamicShadow = false;   // grama sem sombra propria (o normal em jogos; sombra custa muito mais)
	V.bReceivesDecals = false;
	G->GrassVarieties.Add(V);
	G->bEnableDensityScaling = true; // grass.DensityScale (qualidade) muda a densidade
	G->PostEditChange();
	return G;
#else
	return nullptr;
#endif
}

UMaterial* UEAWEditorTools::CriarMaterialTerreno(const FString& Caminho, ULandscapeGrassType* Grama)
{
#if WITH_EDITOR
	UMaterial* M = EAWNewAsset<UMaterial>(Caminho);
	UMaterialExpressionWorldPosition* WP = EAWExpr<UMaterialExpressionWorldPosition>(M, -1800, 0);
	UMaterialExpressionComponentMask* XY = EAWExpr<UMaterialExpressionComponentMask>(M, -1600, 0);
	XY->Input.Expression = WP; XY->R = 1; XY->G = 1; XY->B = 0; XY->A = 0;

	UMaterialExpression* UVGrama = EAWMul(M, XY, 0, nullptr, 1.f / 400.f, -1400, -300);   // 4 m
	UMaterialExpression* UVTerra = EAWMul(M, XY, 0, nullptr, 1.f / 300.f, -1400, 100);    // 3 m
	UMaterialExpression* UVMacro = EAWMul(M, XY, 0, nullptr, 1.f / 6000.f, -1400, 400);   // 60 m (quebra a repeticao)
	UMaterialExpression* UVManchas = EAWMul(M, XY, 0, nullptr, 1.f / 4500.f, -1400, 600); // manchas de terra

	UMaterialExpressionTextureSample* GramaD = EAWTex(M, TEXT("/Game/StarterContent/Textures/T_Ground_Grass_D.T_Ground_Grass_D"), UVGrama, false, -1100, -400);
	UMaterialExpressionTextureSample* GramaN = EAWTex(M, TEXT("/Game/StarterContent/Textures/T_Ground_Grass_N.T_Ground_Grass_N"), UVGrama, true, -1100, -150);
	UMaterialExpressionTextureSample* TerraD = EAWTex(M, TEXT("/Game/StarterContent/Textures/T_Ground_Gravel_D.T_Ground_Gravel_D"), UVTerra, false, -1100, 100);
	UMaterialExpressionTextureSample* TerraN = EAWTex(M, TEXT("/Game/StarterContent/Textures/T_Ground_Gravel_N.T_Ground_Gravel_N"), UVTerra, true, -1100, 300);
	UMaterialExpressionTextureSample* Macro = EAWTex(M, TEXT("/Game/StarterContent/Textures/T_Perlin_Noise_M.T_Perlin_Noise_M"), UVMacro, false, -1100, 500);
	UMaterialExpressionTextureSample* Ruido = EAWTex(M, TEXT("/Game/StarterContent/Textures/T_Perlin_Noise_M.T_Perlin_Noise_M"), UVManchas, false, -1100, 700);

	// Mascara de terra = saturate((ruido - 0.62) * 6): poucas manchas de terra batida no campo.
	UMaterialExpressionAdd* Sub = EAWExpr<UMaterialExpressionAdd>(M, -850, 700);
	Sub->A.Connect(1, Ruido); Sub->ConstB = -0.62f;
	UMaterialExpressionClamp* Mask = EAWExpr<UMaterialExpressionClamp>(M, -500, 700);
	Mask->Input.Expression = EAWMul(M, Sub, 0, nullptr, 6.f, -700, 700);
	Mask->MinDefault = 0.f; Mask->MaxDefault = 1.f;

	UMaterialExpression* Variacao = EAWLerp(M, EAWConst(M, 0.7f, -850, 450), EAWConst(M, 1.15f, -850, 520), Macro, 1, -700, 480);
	UMaterialExpression* CorGrama = EAWMul(M, GramaD, 0, Variacao, 0.f, -500, -400);
	UMaterialExpression* CorTerra = EAWMul(M, TerraD, 0, EAWColor(M, FLinearColor(0.75f, 0.58f, 0.42f), -850, 200), 0.f, -500, 100);

	M->BaseColor.Expression = EAWLerp(M, CorGrama, CorTerra, Mask, 0, -200, -200);
	M->Normal.Expression = EAWLerp(M, GramaN, TerraN, Mask, 0, -200, 100);
	M->Roughness.Expression = EAWConst(M, 0.9f, -200, 300);
	M->Specular.Expression = EAWConst(M, 0.2f, -200, 360);

	if (Grama)
	{
		UMaterialExpressionLandscapeGrassOutput* Out = EAWExpr<UMaterialExpressionLandscapeGrassOutput>(M, 0, 700);
		UMaterialExpressionOneMinus* SemTerra = EAWExpr<UMaterialExpressionOneMinus>(M, -250, 700);
		SemTerra->Input.Expression = Mask;
		Out->GrassTypes.SetNum(1);
		Out->GrassTypes[0].Name = TEXT("Grama");
		Out->GrassTypes[0].GrassType = Grama;
		Out->GrassTypes[0].Input.Expression = SemTerra;
	}

	M->PostEditChange();
	return M;
#else
	return nullptr;
#endif
}

FString UEAWEditorTools::CriarTerreno(UMaterialInterface* Material, int32 Componentes, float AlturaMorros)
{
#if WITH_EDITOR
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World) { return TEXT("sem mundo do editor"); }

	const int32 Sections = 2, QuadsPerSection = 63, QPC = Sections * QuadsPerSection;
	const int32 Size = Componentes * QPC + 1;
	const float Meio = (Size - 1) * 0.5f;
	TArray<uint16> Alturas;
	Alturas.SetNumUninitialized(Size * Size);
	float ZMin = 1e9f, ZMax = -1e9f;
	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			const float WX = (X - Meio) * 100.f, WY = (Y - Meio) * 100.f;   // cm
			const float Morros = FMath::Sin(WX / 9000.f) * FMath::Cos(WY / 11000.f) * 0.7f
				+ FMath::Sin((WX + WY) / 3500.f) * 0.25f
				+ FMath::Sin(WX / 900.f + 1.3f) * FMath::Sin(WY / 1300.f) * 0.05f;
			const float R = FMath::Sqrt(WX * WX + WY * WY);
			const float Fade = FMath::SmoothStep(3000.f, 12000.f, R);       // centro plano (30 m), morros depois de 120 m
			const float Z = Morros * AlturaMorros * Fade;
			ZMin = FMath::Min(ZMin, Z); ZMax = FMath::Max(ZMax, Z);
			Alturas[Y * Size + X] = (uint16)FMath::Clamp(FMath::RoundToInt(32768.f + Z * 128.f / 100.f), 0, 65535);
		}
	}

	TMap<FGuid, TArray<uint16>> HeightData;
	HeightData.Add(FGuid(), MoveTemp(Alturas));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> Camadas;
	Camadas.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	ALandscape* L = World->SpawnActor<ALandscape>(FVector(-Meio * 100.f, -Meio * 100.f, 0.f), FRotator::ZeroRotator);
	L->bCanHaveLayersContent = false;
	L->LandscapeMaterial = Material;
	L->SetActorRelativeScale3D(FVector(100.f, 100.f, 100.f));
	L->Import(FGuid::NewGuid(), 0, 0, Size - 1, Size - 1, Sections, QuadsPerSection, HeightData, nullptr, Camadas, ELandscapeImportAlphamapType::Additive);
	if (ULandscapeInfo* Info = L->GetLandscapeInfo()) { Info->UpdateLayerInfoMap(L); }
	L->SetActorLabel(TEXT("Terreno"));
	return FString::Printf(TEXT("terreno %d x %d m, %d componentes, altura %.0f..%.0f cm"),
		Size - 1, Size - 1, L->LandscapeComponents.Num(), ZMin, ZMax);
#else
	return TEXT("so no editor");
#endif
}

int32 UEAWEditorTools::ConstruirMapasGrama()
{
#if WITH_EDITOR
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World) { return -1; }
	if (GShaderCompilingManager) { GShaderCompilingManager->FinishAllCompilation(); }
	int32 Desatualizados = 0;
	for (TActorIterator<ALandscapeProxy> It(World); It; ++It)
	{
		It->BuildGrassMaps();
		Desatualizados += It->GetOutdatedGrassMapCount();
	}
	return Desatualizados;
#else
	return -1;
#endif
}
