// Source pixel coordinates. This file is the shared atlas/preview metadata.
window.PLAYER_SPRITE = {
  version: 4,
  direction: 'front_three_quarter',
  integratedInGame: false,
  body: {
    image: 'body_atlas.png',
    width: 1448,
    height: 1086,
    columns: 4,
    rows: 3,
    cell: [362, 362],
    root: [181, 355],
    alphaCutoff: 128,
    previewCell: 64
  },
  axe: {
    image: 'axe.png',
    width: 1024,
    height: 1536,
    rect: [315, 192, 394, 1152],
    grip: [197, 328],
    previewHeight: 50,
    alphaCutoff: 128
  },
  // Hand coordinates are initial visual alignment values in each 362px cell.
  // They are independent of the 3D player's socket and metre dimensions.
  clips: [
    { name: 'idle', label: '대기', fps: 3, frames: [
      { cell: [0, 0], hand: [95, 256], angle: 65 },
      { cell: [1, 0], hand: [95, 254], angle: 64 },
      { cell: [2, 0], hand: [95, 259], angle: 65 },
      { cell: [3, 0], hand: [95, 261], angle: 66 }
    ] },
    { name: 'walk', label: '걷기', fps: 6, frames: [
      { cell: [0, 1], hand: [97, 237], angle: 62 },
      { cell: [1, 1], hand: [96, 248], angle: 68 },
      { cell: [2, 1], hand: [96, 239], angle: 64 },
      { cell: [3, 1], hand: [96, 245], angle: 68 }
    ] },
    { name: 'run', label: '달리기', fps: 8, frames: [
      { cell: [0, 2], hand: [98, 222], angle: 60 },
      { cell: [1, 2], hand: [110, 208], angle: 72 },
      { cell: [2, 2], hand: [98, 226], angle: 60 },
      { cell: [3, 2], hand: [110, 216], angle: 72 }
    ] }
  ]
};
