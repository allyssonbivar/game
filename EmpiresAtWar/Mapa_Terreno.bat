@echo off
rem Abre o jogo no mapa de teste com terreno e grama (1 km, morros, grama 3D). Ver gamewarlog: Estado atual.
rem Teclas de console uteis: stat fps / stat unit / stat foliage / grass.DensityScale 0.5 + grass.FlushCache / grass.Enable 0
set UE="C:\Program Files\Epic Games\UE_4.27\Engine\Binaries\Win64\UE4Editor.exe"
start "EAW Terreno" %%UE%% "%%~dp0EmpiresAtWar.uproject" /Game/Mapas/Teste_Terreno -game -windowed -ResX=1600 -ResY=900 -ExecCmds="stat fps,stat unit"
