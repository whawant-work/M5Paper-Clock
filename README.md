# M5Paper Clock

M5Paper v1.x의 E-Ink 화면에 한국 표준시, 날짜, 배터리 잔량과 전압을 표시하는 저전력 시계입니다.

부팅할 때 WiFi를 통해 NTP 서버와 시간을 동기화한 후 WiFi를 끄고, 평상시에는 Light Sleep과 부분 화면 갱신을 사용해 소비 전력을 줄입니다.

## 주요 기능

- WiFi를 통한 NTP 시간 동기화
- 한국 표준시(KST, UTC+9) 표시
- `HH:MM` 형식의 분 단위 시계
- 날짜와 영문 요일 표시
- 배터리 잔량(%)과 전압(mV) 표시
- 동기화된 UTC 시간을 M5Paper 하드웨어 RTC에 저장
- 매분 시간 영역만 빠르게 부분 갱신
- 날짜와 배터리 정보가 변경된 경우에만 해당 영역 갱신
- 매시 정각에 고품질 전체 화면 리프레시
- 휠 Down 클릭으로 수동 전체 화면 리프레시
- 화면 갱신 사이에 ESP32 및 E-Ink 컨트롤러 절전
- 사용하지 않는 IMU, 마이크, 스피커, 외부 5V 출력 비활성화

## 지원 하드웨어

- M5Paper v1.x
- 2.4GHz WiFi 네트워크

이 프로젝트는 PlatformIO의 `m5stack-fire` 보드 정의를 사용합니다. M5Unified가 실행 시 M5Paper v1.x 하드웨어를 감지하며, 16MB Flash와 PSRAM 설정은 `platformio.ini`에 포함되어 있습니다.

PaperS3 및 다른 M5Paper 계열은 핀, 보드 정의와 전원 관리 방식이 다르므로 현재 설정을 그대로 사용할 수 없습니다.

## 개발 환경

- PlatformIO
- Arduino Framework for ESP32
- M5Unified
- M5GFX

라이브러리는 `platformio.ini`의 `lib_deps`를 통해 자동으로 설치됩니다.

## WiFi 설정

예제 설정 파일을 로컬 설정 파일로 복사합니다.

```bash
cp -n include/secrets.example.h include/secrets.h
```

`include/secrets.h`에 실제 WiFi 정보를 입력합니다.

```cpp
#pragma once

constexpr char WIFI_SSID[] = "YOUR_WIFI_SSID";
constexpr char WIFI_PASSWORD[] = "YOUR_WIFI_PASSWORD";
```

`include/secrets.h`는 `.gitignore`에 등록되어 있어 저장소에 포함되지 않습니다.

## 빌드 및 업로드

펌웨어를 빌드합니다.

```bash
pio run -e m5paper
```

USB로 연결된 M5Paper에 업로드합니다.

```bash
pio run -e m5paper -t upload
```

PlatformIO 실행 파일이 PATH에 없다면 설치된 PlatformIO 실행 파일의 전체 경로를 사용해야 합니다.

## 화면 구성

화면은 가로 방향으로 표시됩니다.

| 위치 | 내용 |
| --- | --- |
| 왼쪽 상단 | `KOREA STANDARD TIME` |
| 오른쪽 상단 | 배터리 잔량과 전압, 예: `BATTERY 85%  4120mV` |
| 중앙 | 현재 시각, 예: `09:43` |
| 하단 | 날짜와 요일, 예: `2026-08-19  Wednesday` |

## 동작 방식

1. M5Paper와 E-Ink 화면을 초기화합니다.
2. WiFi에 연결합니다. 연결 제한 시간은 15초입니다.
3. NTP 서버의 실제 동기화 완료 상태를 최대 30초 동안 기다립니다.
4. 동기화된 UTC 시간을 하드웨어 RTC에 저장합니다.
5. WiFi를 완전히 종료합니다.
6. 전체 시계 화면을 한 번 표시합니다.
7. 다음 분 경계까지 Light Sleep 상태로 대기합니다.
8. 매분 시간 영역만 갱신하고 다시 절전 상태로 들어갑니다.

NTP 서버는 다음 순서로 사용됩니다.

- `kr.pool.ntp.org`
- `time.google.com`
- `pool.ntp.org`

## 화면 리프레시

일반적인 분 단위 갱신은 전력 소비와 갱신 시간을 줄이기 위해 `epd_fast` 모드를 사용합니다.

잔상을 줄이기 위해 다음 상황에서는 `epd_quality` 모드로 전체 화면을 갱신합니다.

- 부팅 후 첫 화면 표시
- 매시 정각
- 휠 Down 클릭

M5Paper v1.x의 가로 화면 구성에서 휠 Down은 GPIO39를 사용합니다. 이 핀은 Light Sleep 깨우기 소스로도 설정되어 있어 절전 중에 눌러도 바로 전체 리프레시가 실행됩니다.

## 저전력 동작

- WiFi는 NTP 동기화가 끝나면 종료됩니다.
- ESP32는 다음 분까지 Light Sleep 상태로 대기합니다.
- E-Ink 컨트롤러는 대기 중 Power Save 상태로 전환됩니다.
- 터치 패널은 깨우기 소스로 사용하지 않습니다.
- 외부 포트의 5V 출력은 비활성화됩니다.
- IMU, 마이크와 스피커는 초기화하지 않습니다.

외부 Grove 장치에 5V 전원을 공급해야 한다면 `src/main.cpp`의 다음 설정을 변경해야 합니다.

```cpp
config.output_power = true;
```

이 경우 소비 전력이 증가합니다.

## 시간대 변경

기본 시간대는 한국 표준시입니다.

```cpp
constexpr char TIMEZONE[] = "KST-9";
```

다른 지역을 사용하려면 `src/main.cpp`의 `TIMEZONE`을 해당 POSIX 시간대 문자열로 변경합니다.

## 오류 화면

| 메시지 | 원인 |
| --- | --- |
| `WiFi setup required` | `include/secrets.h`에 WiFi 정보가 설정되지 않음 |
| `WiFi connection failed` | SSID 또는 비밀번호 오류, 신호 문제, 연결 시간 초과 |
| `NTP sync failed` | 인터넷 또는 NTP 서버 연결 실패 |

오류가 발생하면 잘못된 RTC 시간을 시계로 표시하지 않고 오류 화면을 유지합니다. 설정이나 네트워크 상태를 수정한 후 장치를 재부팅하면 다시 동기화를 시도합니다.

## 프로젝트 구조

```text
M5Paper-Clock/
├── include/
│   ├── secrets.example.h
│   └── secrets.h          # 로컬 전용, Git에서 제외
├── src/
│   └── main.cpp
├── platformio.ini
└── README.md
```
