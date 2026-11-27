#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EAWEditorTools.generated.h"

class USkeletalMesh;
class UMaterial;
class UMaterialInterface;
class UStaticMesh;
class ULandscapeGrassType;

/** Ferramentas do editor chamadas pelos scripts Python (Scripts/*.py). Nao fazem nada no jogo final. */
UCLASS()
class EMPIRESATWAR_API UEAWEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Refaz o PhysicsAsset do esqueleto com um corpo por osso principal (pelve, coluna, pescoco, cabeca,
	 * bracos, antebracos, maos, coxas, canelas, pes). O gerado na importacao tinha so 4 corpos (bug #41).
	 * Devolve a lista de corpos criados.
	 */
	UFUNCTION(BlueprintCallable, Category = "EAW|Editor")
	static FString RebuildPhysicsAsset(USkeletalMesh* Mesh, float MinBoneSize = 6.f);

	/** Material da grama (folhas em 2 lados, folhagem translucida, cor da base ate a ponta pela coord. U, vento). */
	UFUNCTION(BlueprintCallable, Category = "EAW|Editor")
	static UMaterial* CriarMaterialGrama(const FString& Caminho);

	/** Tipo de grama do Landscape: Densidade = tufos por 100 m2; corte (cm) comeca em Inicio e termina em Fim. */
	UFUNCTION(BlueprintCallable, Category = "EAW|Editor")
	static ULandscapeGrassType* CriarTipoGrama(const FString& Caminho, UStaticMesh* Malha, UMaterialInterface* Material, float Densidade, int32 Inicio, int32 Fim);

	/** Material do terreno: grama + manchas de terra (ruido Perlin do Starter Content); a grama nasce fora da terra. */
	UFUNCTION(BlueprintCallable, Category = "EAW|Editor")
	static UMaterial* CriarMaterialTerreno(const FString& Caminho, ULandscapeGrassType* Grama);

	/** Cria um Landscape de Componentes x Componentes (126 quads de 1 m cada) no mundo aberto do editor, com morros suaves
	 *  e o centro (raio 30 m) plano na altura 0. */
	UFUNCTION(BlueprintCallable, Category = "EAW|Editor")
	static FString CriarTerreno(UMaterialInterface* Material, int32 Componentes, float AlturaMorros);

	/** Constroi e guarda no mapa os "mapas de grama" de todos os Landscapes (fora do editor a grama so nasce com eles).
	 *  Devolve quantos componentes continuam desatualizados (0 = ok). */
	UFUNCTION(BlueprintCallable, Category = "EAW|Editor")
	static int32 ConstruirMapasGrama();
};
