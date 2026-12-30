@echo off
rem Enter the course environment. The first run builds the image.
rem Kernel source and build output stay in the Docker volume "linux-build".
docker image inspect linux-course:1 >nul 2>&1
if errorlevel 1 docker build -t linux-course:1 "%~dp0env"
docker run --rm -it -v "%~dp0.:/course" -v linux-build:/build -p 127.0.0.1:8080:8080 linux-course:1
