# 바바리안 장비 창 일러스트

- 결과: `barbarian_portrait.png` (RGBA PNG). 게임의 WIC 로더가 원본 알파를 그대로 사용한다.
- 제작: 내장 image_gen / imagegen 스킬. 2026-10-10.
- 용도: 장비 창의 실루엣을 대신하는 8등신 전신 그림. 게임 3D 모델이나 장비 외형 변경은 아니다.
- 사용자 피드백: 반실사 느낌을 제거하고 비요른 얀델 웹툰의 카툰풍 선·명암으로 변경. 신발은 가죽 샌들.
- 참고: 사용자가 제공한 웹툰 이미지 `codex-clipboard-5be68f0e-dc90-4b1a-bfcc-54476cd1aa3c.png`의 얼굴·머리·복장. 첫 반실사 시안과 부츠 시안은 게임에 포함하지 않았다.

## 스타일 수정 프롬프트

Use case: style-transfer. Image 1 is the edit target: keep its full-body inventory portrait composition and adult eight-heads-tall proportions. Image 2 is the user's desired WEBTOON face, hair, costume, tattoo, drawing style reference of Bjorn Yandel from Surviving the Game as a Barbarian. Completely redraw image 1 to match the CARTOON WEBTOON style of image 2. User disliked image 1's glamorous oily realistic face. Make face match image 2: short angular straight spiky brown hair, small sharp assertive eyes, thick simple brows, angular youthful adult square jaw, blunt straight nose drawn with just a few strokes, thin plain mouth and determined matter-of-fact expression. Not a fashion model, not handsome semi-realistic romance illustration, not glossy sensual lips, no painterly skin, no strand-by-strand hair. Use bold clean ink contours, simple broad flat colors and only two/three flat cel-shadow tones, graphic stylized muscles like image 2. Match image 2's SIMPLE gray geometric ring-and-band shoulder tattoo, simple leather strap and rectangular buckle, bare muscular chest, dark red waistcloth, cream fur trims, leather bracers and boots. Remove image 1's fussy little rivets, filigree, excessive jewelry and too many leather layers. Stern rough strong barbarian, calm neutral standing pose with empty hands near hips, entire head and both boots visible, centered tall body, eight-heads adult proportion, not chibi. Single isolated figure on genuinely transparent alpha background. No text, no UI frame, no weapon, no scenery, no floor shadow, no checkerboard painted into image.

## 최종 샌들 수정 프롬프트

Use case: precise-object-edit. Change ONLY the footwear of this full-body barbarian inventory illustration. Replace BOTH tall closed leather boots and their calf fur cuffs with simple dark-brown LEATHER SANDALS: sturdy flat leather soles, broad straps across the insteps and narrow leather ties around the ankles, open toes with all toes naturally visible, bare calves. The character's feet remain planted in exactly the same position. Keep absolutely everything else unchanged: identical mature angular cartoon webtoon face, short brown spiky hair, eight-heads-tall muscular adult body, tattoo, chest strap, belt, red loincloth, bracers, pose, proportions, linework, flat cel shading, framing, resolution and transparent background. No closed shoes, no boot shafts, no sock, no shin armor. Keep whole head and both sandals visible. Output genuinely transparent alpha background with no text, no floor, no shadow, no new props.
