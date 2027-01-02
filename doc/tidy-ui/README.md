# Tidy UI for the Canon 5D Mark III

[한국어 설명](#한국어)

A cleaner look for Magic Lantern on the 5D Mark III: the settings menu, the information
bars, and everything that is drawn over the live image. The features and the button
controls are the same as in the original.

> **Tested on one camera (December 2026).** On a real 5D Mark III with firmware 1.2.3 it
> starts from an SD card, the new screens show correctly, and short recordings work: normal
> (H.264) clips, and two RAW clips (1920x1280, 14-bit lossless, 24 and 42 seconds, CF card) without
> a lost frame. The RAW clips were recorded before the live picture for 3:2 was changed; since then
> only the picture on the screen was checked. Longer recordings and long use are not tested yet,
> and for firmware 1.1.3 it was only compiled. There is no download here. If you build it and try
> it, you do so at your own risk.
>
> **New in January 2027, not seen on the camera yet** (only tested on a computer with the real drawing
> code): the upright bars for a vertically held camera, the larger distance between the spotmeter and
> its number, no flicker when turning the shutter dial in photo mode, and no black borders for half a
> second when entering movie mode with 3:2 RAW video.

The pictures below are not photos of a camera. They were made on a computer with the real
drawing code; the landscape and all the values are examples.

## Settings menu

| Original | Tidy UI |
|---|---|
| ![Original menu](menu-before.png) | ![Tidy menu](menu-after.png) |
| ![Original submenu](submenu-before.png) | ![Tidy submenu](submenu-after.png) |
| ![Original list of choices](choices-before.png) | ![Tidy list of choices](choices-after.png) |

- Values are aligned to the right, and ON/OFF items have a switch.
- One accent color shows what is selected and what is enabled.
- Submenus use the whole screen and show where you are.

## Shooting screen

| Original | Tidy UI |
|---|---|
| ![Original movie screen](live-before.png) | ![Tidy movie screen](live-after.png) |
| ![Original photo screen](photo-before.png) | ![Tidy photo screen](photo-after.png) |

- Every item has its own place, so nothing jumps around when a value changes.
- Exposure settings are large and white; the rest is small and gray.
- Normal (H.264) recording shows one red dot, next to the time. Canon's own dot in the top right
  corner is hidden. To do that, Canon's screen is paused for a moment when you start or stop
  recording with the button (3 seconds at most). A black box may still show for a moment in that
  corner when recording stops by itself, for example when the card is full.
- Canon's bottom bar no longer covers ours when you press the shutter button halfway, in movie
  mode and in photo mode (firmware 1.2.3 only). This also hides Canon's exposure scale and the
  number of shots left; press INFO to see them. If the card is full or missing, Canon still shows
  everything, including its warning.
- 3:2 RAW video (1920x1280) shows Canon's real-time color picture on the whole screen, and the
  information bars become see-through, like in photo mode. The solid black that Canon paints above
  and below the 16:9 area is erased, so almost the whole recorded frame is visible. The original
  shows its own smaller and slower preview here, so the bars don't cover the image; you can still
  select it with Preview: Framing. Other sizes are unchanged. Using Canon's picture for 3:2 is not
  a new idea: [Danne's build](https://github.com/dannephoto/magic-lantern_dannephoto) does it too.
  No code was copied from it.

## Camera held vertically

| Photo | 3:2 RAW video, recording |
|---|---|
| ![Vertical photo screen](vertical-photo-after.png) | ![Vertical movie screen](vertical-movie-after.png) |

- In LiveView, the information bars, the histogram, the waveform and the spotmeter turn with the
  camera, so you can read them without tilting your head. The graphs look the same as before.
- There is less room, so each bar only shows the most important values. The audio meters are not
  shown.
- The bars don't turn while recording or while the shutter button is pressed halfway: turn the
  camera first, then start recording.
- Canon's menus and messages and the Magic Lantern menu don't turn.
- To turn it off: **Display > Vertical info bars**.

## Changing a setting over the live image

| Original | Tidy UI |
|---|---|
| ![Original setting line](setting-before.png) | ![Tidy setting line](setting-after.png) |

There is no background behind the text, only a thin outline, so it hides very little of
the image.

## More screens

| Recording, with waveform and clipping warning | RAW histogram, spotmeter and audio meters |
|---|---|
| ![Recording](recording-after.png) | ![Shooting aids](aids-after.png) |

The histogram and waveform graphs are the original ones. Only the text of the RAW histogram
(such as `EV`) moved from inside the graph to above it.

The number of the spotmeter keeps some distance from its frame. If Canon's focus box would cross
it, it is placed just below that box, and it is drawn again when the box disappears.

| Notification | File manager |
|---|---|
| ![Notification](notification-after.png) | ![File manager](files-after.png) |

## Turning parts of it off

Each part has its own switch in `platform/5D3.123/features.h` (and `platform/5D3.113/features.h`).
Remove the line and rebuild to get the original look back:

| Switch | What it changes |
|---|---|
| `FEATURE_TIDY_MENU` | settings menu |
| `FEATURE_TIDY_LV_MENU` | setting line over the live image |
| `FEATURE_TIDY_LVINFO` | information bars (movie mode), one red dot, Canon's bottom bar at half-press |
| `FEATURE_TIDY_VERTICAL` | upright bars when the camera is held vertically; needs `FEATURE_TIDY_LVINFO` and `FEATURE_TIDY_GRAPHS` |
| `FEATURE_TIDY_PHOTO_BARS` | information bars (photo mode); needs `FEATURE_TIDY_LVINFO` |
| `FEATURE_TIDY_RAW_PREVIEW` | real-time picture and see-through bars for 3:2 RAW video; needs `FEATURE_TIDY_LVINFO` |
| `FEATURE_TIDY_GRAPHS` | spotmeter, audio meters, position of the histogram text |
| `FEATURE_TIDY_NOTIFY` | notifications |
| `FEATURE_TIDY_FILE_MAN` | file manager; needs `FEATURE_TIDY_MENU` |

Based on [magiclantern_simplified](https://github.com/reticulatedpines/magiclantern_simplified)
(June 2025). This is a personal project and not an official Magic Lantern release.
The code was written with the help of AI (Claude).

---

## 한국어

캐논 5D Mark III용 매직랜턴의 화면을 깔끔하게 정돈한 버전이에요. 설정 메뉴, 촬영 정보 줄,
촬영 화면 위에 그려지는 표시를 바꿨고, 기능과 버튼 조작은 원본과 같아요.

> **실제 카메라 한 대에서 확인했어요(2026년 12월).** 펌웨어 1.2.3인 5D Mark III에서 SD카드로
> 켜지고, 새 화면과 짧은 일반(H.264) 녹화가 잘 돼요. RAW 영상 두 개(1920x1280, 14비트 무손실, 24초와
> 42초, CF카드)도 빠진 프레임 없이 찍혔어요. 이 RAW 영상은 3:2 화면을 바꾸기 전에 찍은 것이고, 바꾼
> 뒤에는 화면이 잘 보이는 것까지만 확인했어요. 더 긴 녹화와 오래 쓰는 시험은 아직 하지 않았고, 펌웨어
> 1.1.3은 빌드만 확인했어요. 설치 파일은 제공하지 않아요. 직접 빌드해서 쓸 때 생기는 문제는 본인
> 책임이에요.
>
> **2027년 1월에 더한 것 중 아직 카메라에서 보지 못한 것**(컴퓨터에서 실제 그리기 코드로만 시험했어요):
> 카메라를 세로로 들 때 똑바로 서는 정보 줄, 측정점과 숫자 사이의 넓어진 간격, 사진 모드에서 셔터
> 다이얼을 돌릴 때의 깜빡임 없애기, 3:2 RAW로 영상 모드에 들어갈 때 0.5초쯤 보이던 검은 띠 없애기.

위의 그림은 카메라를 찍은 사진이 아니라, 실제 화면 그리기 코드를 컴퓨터에서 실행해 만든
것이에요. 풍경과 숫자는 예시예요.

- **설정 메뉴:** 값을 오른쪽에 맞추고, 켜고 끄는 항목은 스위치로 보여줘요.
- **촬영 화면:** 항목마다 자리가 정해져 있어서 값이 바뀌어도 움직이지 않아요.
- **녹화 표시:** 일반(H.264) 녹화 때 빨간 점을 시간 옆에 하나만 보여요. 오른쪽 위에 나오던 캐논의
  점은 숨겨요. 그래서 버튼으로 녹화를 시작하거나 멈출 때 캐논 화면이 잠깐(길어도 3초) 멈춰요.
  카드가 꽉 차서 녹화가 저절로 멈출 때는 그 자리에 검은 박스가 잠깐 보일 수도 있어요.
- **반셔터:** 영상 모드와 사진 모드에서 셔터를 반만 눌러도 캐논 아래쪽 표시가 정보 줄을 가리지
  않아요(펌웨어 1.2.3만). 캐논의 노출 눈금과 남은 사진 수도 함께 숨겨지고, INFO 버튼으로 볼 수
  있어요. 카드가 꽉 찼거나 없을 때는 캐논 표시와 경고가 그대로 나와요.
- **세로로 들 때:** 라이브 뷰의 정보 줄, 히스토그램, 파형 그래프, 측정점이 똑바로 서요. 자리가 좁아서
  중요한 값만 나오고, 소리 막대는 나오지 않아요. 녹화 중이거나 반셔터를 누르고 있을 때는 방향이
  바뀌지 않으니, 카메라를 먼저 돌린 뒤 녹화를 시작하세요. 캐논 화면과 매직랜턴 메뉴는 돌아가지
  않아요. **Display > Vertical info bars**에서 끌 수 있어요.
- **3:2 RAW 영상(1920x1280):** 캐논의 부드러운 컬러 화면을 LCD 전체에 보여주고, 정보 줄은 사진 모드처럼
  반투명해져요. 캐논이 16:9 바깥에 칠하는 검은 띠도 지워서, 찍히는 화면이 거의 다 보여요. 원본은 줄이
  영상을 가리지 않게 작고 느린 자체 화면을 보여줘요. 그 화면은 Preview: Framing으로 고를 수 있어요.
  다른 크기는 그대로예요. 3:2에서 캐논 화면을 쓰는 방법은
  [Danne 버전](https://github.com/dannephoto/magic-lantern_dannephoto)에서도 쓰고 있어요. 코드를
  가져오지는 않았어요.
- **촬영 중 설정 바꾸기:** 배경 없이 테두리 있는 글자만 보여서 영상을 거의 가리지 않아요.
- **그 밖에:** 측정점, 소리 막대, 알림, 파일 관리자도 같은 모양으로 맞췄어요. 히스토그램과 파형 그래프는
  원본 그대로이고, RAW 히스토그램의 글자(`EV` 등)만 그래프 위로 옮겼어요. 측정점의 숫자는 틀에서 조금
  띄웠고, 캐논 초점 네모와 겹칠 때는 그 네모 바로 아래에 나와요.

부분마다 `features.h`의 `FEATURE_TIDY_*` 줄을 지우고 다시 빌드하면 원래 모양으로 돌아가요.
개인이 만든 것이고, 매직랜턴 공식 버전이 아니에요. 코드는 AI(Claude)의 도움을 받아 만들었어요.
