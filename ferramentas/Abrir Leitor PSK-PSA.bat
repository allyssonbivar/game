@echo off
cd /d "%~dp0"
python psk_psa_report.py %*
if errorlevel 1 pause
