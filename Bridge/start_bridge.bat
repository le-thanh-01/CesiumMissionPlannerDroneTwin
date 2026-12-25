@echo off
:start
cls
:: Lệnh bắt buộc để hiển thị tiếng Việt có dấu
chcp 65001 > nul
REM ===========================================================
REM  DroneTwin - Khởi động Python bridge
REM  File này cần được đặt cùng thư mục với mavlink_to_unreal.py
REM ===========================================================
setlocal
cd /d "%~dp0"

echo.
echo  === DroneTwin Bridge ===
echo.

REM --- Kiểm tra Python ---
python --version >nul 2>&1
if errorlevel 1 (
    echo [X] Không tìm thấy Python trong PATH.
    echo     Truy cập python.org để tải Python nếu chưa cài và nhớ chọn "Add Python to PATH".
    pause
    exit /b 1
)

REM --- Kiểm tra pymavlink ---
python -c "import pymavlink" >nul 2>&1
if errorlevel 1 (
    echo [!] Chưa có pymavlink. Đang cài...
    python -m pip install --upgrade pip
    python -m pip install pymavlink
    if errorlevel 1 (
        echo [X] Cài pymavlink thất bại.
        pause
        exit /b 1
    )
)

REM --- Quét cổng SITL ---
python mavlink_to_unreal.py --scan

echo.
echo  Chọn chế độ:
echo    [1] Demo bay vòng tròn quanh Bách Khoa (không cần Mission Planner - dùng để kiểm tra Unreal Engine)
echo    [2] Kết nối SITL thật  (Mission Planner phải đang chạy SIMULATION)
echo    [3] Kết nối drone thật (đảm bảo kết nối telemetry giữa drone và Mission Planner đã được thiết lập)
echo    [4] Khởi động cầu nối cho SwampDrone
echo    [5] Chạy file log
echo    [6] Thoát
echo.
set /p MODE="  Nhập số từ 1-6: "

if "%MODE%"=="1" goto DEMO
if "%MODE%"=="2" goto SITL
if "%MODE%"=="3" goto REAL
if "%MODE%"=="4" goto SWAMPPORT
if "%MODE%"=="5" goto LOG
goto :eof

:SITL
echo.
python mavlink_to_unreal.py --source auto --unreal 127.0.0.1:14560
goto END_SELECT

:REAL
echo.
python mavlink_to_unreal.py --source udpin:0.0.0.0:14551 --no-control
goto END_SELECT

:DEMO
echo.
python mavlink_to_unreal.py --demo --unreal 127.0.0.1:14560
goto END_SELECT

:SWAMPPORT
echo.
echo [Lưu ý] Mỗi cửa sổ lệnh chỉ kết nối và giám sát 1 cổng cho swampdrone, nếu cần mở nhiều cổng, hãy chạy thêm các cửa sổ mới.
set "S_PORT="
set /p "S_PORT=  Nhập cổng (14570 - 14580): "

if not defined S_PORT goto INVALID_SWAMP_PORT
echo(%S_PORT%| findstr /r "^[0-9][0-9]*$" >nul
if errorlevel 1 goto INVALID_SWAMP_PORT
if %S_PORT% lss 14570 goto INVALID_SWAMP_PORT
if %S_PORT% gtr 14580 goto INVALID_SWAMP_PORT

python mavlink_to_unreal.py --unreal 127.0.0.1:%S_PORT% --no-control
goto END_SELECT

:INVALID_SWAMP_PORT
echo Cổng được chọn không hợp lệ. Vui lòng nhập lại.
goto SWAMPPORT

:LOG
echo.
set /p user_path="Nhập đường dẫn hoặc kéo file .tlog vào đây: "
set "user_path=%user_path:"=%"
if "%user_path%"=="" (
    echo.
    echo Bạn chưa nhập đường dẫn nào.
    pause
    goto LOG
)
if not exist "%user_path%" (
    echo.
    echo file log không tồn tại.
    pause
    goto LOG
) else (
    echo.
    python mavlink_to_unreal.py --replay "%user_path%" --speed 1
    goto END_SELECT
)

:END_SELECT
pause
echo.
echo Chương trình dừng lại do lệnh dừng hoặc lỗi hệ thống.
set /p SELECT="Bạn có muốn khởi động lại chương trình không? [y/n]: "
if "%SELECT%"=="y" goto :start
goto :eof