@echo off
start "" "http://localhost:8080"
python "%~dp0web_dashboard\server.py" %*
pause
