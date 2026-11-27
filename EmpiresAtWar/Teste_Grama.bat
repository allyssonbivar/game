@echo off
rem Mede o peso da grama: densidades 0 (sem grama), 0.25, 0.5 e 1 (10 tufos/m2). ~1,5 min, fecha sozinho.
rem Resultado: linhas "EAWBench" e "total GPU time" em Saved\Logs\EmpiresAtWar.log; capturas em Saved\Testes\Grama_*.png
rem Ligue o carregador: na bateria a placa NVIDIA trava o jogo em 30 FPS e os numeros nao valem.
set UE="C:\Program Files\Epic Games\UE_4.27\Engine\Binaries\Win64\UE4Editor.exe"
%%UE%% "%%~dp0EmpiresAtWar.uproject" /Game/Mapas/Teste_Terreno -game -windowed -ResX=1600 -ResY=900 -EAWBench=0,0.25,0.5,1
findstr /C:"EAWBench: densidade" /C:"total GPU time" "%%~dp0Saved\Logs\EmpiresAtWar.log"
pause
