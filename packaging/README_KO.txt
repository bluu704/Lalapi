Mintleaf Audio 악기 모음 (Windows 64비트)
==========================================

들어 있는 것
------------
1. LALAPI Voice    : MIDI로 연주하는 노래·말소리 악기
2. LALAPI Guitar   : 일렉 기타 소리를 따라 노래하는 목소리
3. UTA Stomp       : UTAU 보이스뱅크를 쓰는 보컬 이펙터 페달 (기타 / MIDI)
4. Nocturne Piano  : 모델링·샘플 피아노 18종 + 이펙트

각 악기는 두 가지 형태로 들어 있습니다.
- VST3 플러그인 : DAW(큐베이스, FL Studio, 리퍼, 에이블톤 등)에서 사용
- Standalone   : DAW 없이 바로 실행하는 프로그램 (.exe)


설치
----
1. 압축을 풀고 install.bat 을 더블클릭합니다. (관리자 권한을 물어보면 "예")
   - VST3  -> C:\Program Files\Common Files\VST3\Mintleaf Audio\
   - 프로그램 -> C:\Program Files\Mintleaf Audio\  (시작 메뉴 > Mintleaf Audio)
2. DAW에서 플러그인 다시 검색(Rescan)을 실행합니다.
   - LALAPI Voice, Nocturne Piano : 악기(Instrument) 트랙
   - LALAPI Guitar, UTA Stomp     : 오디오 트랙의 이펙트(Insert). MIDI로도 연주 가능
3. 지우기: uninstall.bat (Documents\Mintleaf Audio 의 내 프리셋은 남겨둡니다)

설치 없이 쓰려면: VST3 폴더 안의 *.vst3 폴더를 DAW의 VST3 폴더로 복사하고,
Standalone 폴더의 .exe 를 바로 실행해도 됩니다.

※ 서명되지 않은 프로그램이라 처음 실행할 때 Windows SmartScreen 경고가 뜰 수 있습니다.
   "추가 정보" > "실행"을 누르면 됩니다.


Standalone 오디오 / MIDI 설정
-----------------------------
- 화면 오른쪽 위 톱니바퀴 버튼 (VST3에서는 보이지 않습니다. DAW가 설정을 맡습니다)
- 드라이버 종류(ASIO / Windows Audio(WASAPI) / DirectSound), 출력·입력 장치, 샘플레이트,
  버퍼 크기, 사용할 입출력 채널, MIDI 입력 장치를 고릅니다. "Test"로 소리 확인,
  ASIO일 때 "Control Panel"로 오디오 인터페이스 자체 설정 창을 엽니다.
- 아래 상태 줄에 현재 드라이버, 샘플레이트, 버퍼 길이(ms), 대략적인 왕복 지연 시간이 표시됩니다.
- 기타 입력이 있는 악기(LALAPI Guitar, UTA Stomp)는 처음에 하울링 방지를 위해 입력이 꺼져(mute)
  있을 수 있습니다. 위쪽 안내줄의 "Unmute"를 누르거나 설정 창에서 "Mute audio input"을 끄세요.
- 오디오 인터페이스를 쓸 때는 ASIO 드라이버를 고르면 지연이 가장 적습니다.
- 창 위쪽 "Options" 메뉴에서도 같은 설정과 상태 저장/불러오기를 할 수 있습니다.


공통 사용법
-----------
- 프리셋: 위쪽 가운데. < > 로 넘기기, 이름을 눌러 목록, 디스크 버튼 = 저장,
  ... 버튼 = 다른 이름으로 저장 / 가져오기(Import) / 내보내기(Export) / 삭제 / 초기화 / 프리셋 폴더 열기
  내 프리셋 위치: 문서\Mintleaf Audio\<악기 이름>\Presets
- 노브: 드래그로 조절, 더블클릭 = 기본값, Ctrl+드래그 = 미세 조절,
  마우스 휠 = 조절, 오른쪽 클릭 = 값 직접 입력 / 기본값
- 실행 취소 / 다시 실행: 오른쪽 위 화살표 버튼
- 창 크기: 오른쪽 아래 모서리를 끌면 전체가 비율대로 커지고 작아집니다.
- 화면 건반: 마우스로 누르거나, 창을 클릭한 뒤 PC 키보드(A W S E D ...)로 연주할 수 있습니다.


LALAPI Voice / LALAPI Guitar
----------------------------
Phrase 패널 (무엇을 말하고 부를지)
- Talk   : 새 음을 칠 때마다 고른 언어로 자연스럽게 말하듯 이어 부릅니다.
           스타일: Lalapi(귀여운 라라피피) / Speech(말소리) / Soft Hum(허밍) / Scat(스캣)
- Pad    : 12개 음절 중 고른 음절을 계속 부릅니다. 다른 음절을 누를 때까지 유지.
- Lyrics : 가사를 입력하면 음마다 다음 음절을 부릅니다. ("-" 는 앞 음절을 길게 끄는 표시)
- 언어   : 日本語 / 한국어 / English. 바꾸면 그다음 새 음부터 적용됩니다.

키스위치 (Keyswitch 켜짐일 때, C1 아래 건반은 소리 대신 전환에 쓰입니다)
- C0 ~ B0 : 패드 1~12 (Pad 모드로 전환)
- C-1 : Talk      D-1 : Lyrics
- E-1 : 일본어    F-1 : 한국어    G-1 : 영어

Voice 패널
- 음색(Natural / Power / Dark / Husky / Falsetto), Size(목소리 크기·나이), Body, Vowel Blend,
  Tension, Breath, Bright, Consonant(자음 크기), Cons. Len(자음 길이), Humanize
Pitch & Vibrato
- Bounce, Glide(음 사이 미끄러짐), Scoop, Fall, 비브라토 속도·깊이·지연, Vibrato 켜기/끄기
  (비브라토를 꺼도 모드 휠을 올리면 비브라토가 걸립니다)
Play (LALAPI Voice)
- Mode: Poly / Mono / Legato, Legato syllables(이어 칠 때 음절 바꾸기),
  Chord Bass(화음을 치면 아래에 베이스 목소리), Focus(멜로디 강조), Octave, Bend 범위, Spread
Guitar Input (LALAPI Guitar)
- Pitch Snap(음 보정: 끄기/반음/장조/단조/펜타), Key, Input, Gate(잡음 문턱), Pluck Sens(새 음 감지),
  Octave, Bend Follow(벤딩 따라가기), Dry(원래 기타 소리), Voice(목소리 크기)
- 기타 연결: 오디오 인터페이스 Hi-Z 입력에 기타 -> 트랙에 LALAPI Guitar.
  Gate를 잡음보다 조금 높게, 소리가 끊기면 Pluck Sens를 낮추세요.
이펙트: EQ / Comp / Chorus / Delay (리버브는 DAW에서 따로 거세요)


UTA Stomp
---------
- Load Voicebank... : oto.ini 가 들어 있는 UTAU 보이스뱅크 폴더를 고릅니다(한 번 고르면 기억).
  일본어 단독음(CV) 보이스뱅크를 지원합니다. Use Built-in = 내장 목소리로 돌아가기.
- Trigger: Guitar + MIDI / Guitar only / MIDI only
- 페달 노브: VOICE(목소리 크기), DRY(원래 소리), GENDER(포먼트, 목소리 성별 느낌)
- 큰 발판 = 이펙트 켜기/끄기 (꺼지면 원래 소리만 그대로 통과)
- Phrase 패널과 키스위치는 LALAPI와 같습니다.


Nocturne Piano
--------------
- Instrument: < > 로 피아노 18종 선택
  모델링: Concert Grand, Studio Grand, Vintage Upright, Felt Piano, Honky-Tonk, Dark Ballad Grand,
          Electric Tine, Celesta
  샘플:   Grand, Bright Grand, Honky-Tonk, Electric Grand, Tine EP, Suitcase EP, Harpsichord,
          Clavinet, Celesta, Music Box
- Tuning(A4 기준음), Transpose, Output, Audience view(객석에서 듣는 스테레오)
- Piano Character: Tone, Hardness, Dynamics, Vel Curve, Sustain, Release, Width, Unison,
  Stretch(조율 늘림), Hammer, Mechanics(기계 소음), Soundboard, Resonance(페달 공명)
- 이펙트 8종: EQ, Compressor, Tape, Chorus, Phaser, Tremolo/Pan, Delay, Reverb
- 서스테인 페달(CC64) 지원


문제 해결
---------
- 소리가 안 남 (Standalone): 톱니바퀴 > 출력 장치 확인. 기타 악기는 입력 mute 해제.
- 지연이 큼: ASIO 드라이버, 버퍼 128~256 샘플.
- DAW에 안 보임: VST3 폴더 경로 확인 후 플러그인 다시 검색.
- 기타 음을 잘 못 잡음: Gate·Input 조절, 넥 픽업과 톤을 조금 어둡게 하면 더 잘 잡힙니다.


라이선스
--------
이 악기들은 GNU GPL v3 라이선스로 배포됩니다(LICENSES\GNU_GPL_v3.txt).
소스 코드: https://github.com/bluu704/Lalapi
LICENSES 폴더를 보세요. JUCE 프레임워크, VST3 SDK, CMU 발음 사전(BSD),
FluidR3 GM 사운드폰트(MIT), Carlito 글꼴(SIL OFL 1.1), Steinberg ASIO SDK(GPLv3)를 사용했습니다.
