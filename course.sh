#!/bin/bash
# 进入课程环境。第一次运行会先构建镜像。
here=$(cd "$(dirname "$0")" && pwd)
docker image inspect linux-course:1 >/dev/null 2>&1 || docker build -t linux-course:1 "$here/env"
exec docker run --rm -it -v "$here:/course" -v linux-build:/build -p 127.0.0.1:8080:8080 linux-course:1
