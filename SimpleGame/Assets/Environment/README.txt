GameSW HDRI 환경광

이 폴더에 사용할 권한이 있는 HDRI를 environment.hdr라는 이름으로 배치한다.
빌드하면 실행 파일 옆 Assets/Environment/environment.hdr로 복사된다.
실행 중 파일을 교체할 경우 실행 파일 쪽 파일을 교체한 다음 F8로 다시 읽는다.
소스 폴더만 교체한 경우에는 리소스 복사가 이루어지도록 다시 빌드해야 한다.
기본 환경광으로 되돌리려면 실행 파일 옆 HDR 파일을 옮기고 F8을 누른다.
소스 파일을 제거해도 기존 출력 폴더의 파일은 자동 삭제하지 않는다.

지원 형식
  - Radiance RGBE .hdr, FORMAT=32-bit_rle_rgbe
  - 2:1 위도/경도 파노라마 (equirectangular)
  - 해상도 표기: -Y 높이 +X 너비, 최대 8192x4096
  - 채널별 scanline RLE 및 비압축 RGBE 지원
  - 구형 (1,1,1,count) RLE, 다른 축 순서, XYZE와 EXR은 지원하지 않음

적용 범위
  이미지 상반구를 구면 면적과 cosine으로 가중 평균하여 선형 RGB 환경광을 구한다.
  촬영 노출 차이로 장면이 과도하게 밝아지는 것을 줄이기 위해 평균 휘도를 0.72로
  정규화한다. 파일의 RGBE 값을 사용하며 EXPOSURE/COLORCORR 메타데이터는 해석하지 않는다.
  2D 도형에는 표면 법선이 없어 모든 월드 도형에 같은 환경광 색상을 사용한다.
  하늘 배경, 방향별 조명, PBR 반사, 큐브맵과 그림자까지 구현한 IBL은 아니다.
  F2의 조명이 켜져 있어야 환경광 비교가 가능하다.

HDRI 파일은 동봉되어 있지 않다. 파일 누락/지원하지 않는 형식/손상 시에는
기본 청회색 환경광으로 전환하고 콘솔과 HUD의 ENV DEFAULT로 표시한다.
성공하면 HUD의 ENV HDRI로 표시한다. F7은 HDRI와 기본 환경광 사이를 전환한다.

형식 참고: Radiance File Formats
https://floyd.lbl.gov/radiance/refer/filefmts.pdf
