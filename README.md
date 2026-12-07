# embedded_system
speakerController.c 사용법

# MP3 파일인 경우
mpg123 alarm.mp3

# WAV 파일인 경우
aplay alarm.wav

해보기

안되면 sudo apt update && sudo apt install -y mpg123 alsa-utils
입력후 다시 해보기

# 1. 컴파일
gcc -O2 speakerController.c -o speakerController

# 2. 본인 오디오 파일 경로를 인자로 넣어서 테스트 실행
./speakerController alarm.mp3
