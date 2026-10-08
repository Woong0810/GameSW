// Source pixel coordinates. This file is the shared atlas/preview metadata.
window.PLAYER_SPRITE = {
  version: 4,
  direction: 'front_three_quarter',
  integratedInGame: false,
  body: {
    image: 'body_atlas.png',
    width: 1447,
    height: 1087,
    columns: 4,
    rows: 3,
    cell: [362, 362],
    root: [181, 333],
    alphaCutoff: 128,
    previewCell: 64,
    lowerMirrorAxis: 181,
    // Symmetric hip/leg mask keeps the raised fist and free arm unchanged.
    lowerMirrorPolygon: [[105, 240], [257, 240], [292, 285],
                         [307, 362], [55, 362], [70, 285]]
  },
  axe: {
    image: 'axe.png',
    width: 1024,
    height: 1536,
    rect: [315, 192, 394, 1152],
    grip: [197, 328],
    previewHeight: 40,
    alphaCutoff: 128
  },
  // Hand coordinates are initial visual alignment values in each 362px cell.
  // They are independent of the 3D player's socket and metre dimensions.
  clips: [
    { name: 'idle', label: '대기', fps: 3, frames: [
      { rect: [0, 0, 362, 362], hand: [86, 165], angle: 0 },
      { rect: [362, 0, 362, 362], hand: [86, 165], angle: 0 },
      { rect: [724, 0, 362, 362], hand: [86, 165], angle: 0 },
      { rect: [1086, 0, 361, 362], hand: [86, 165], angle: 0 }
    ] },
    { name: 'walk', label: '걷기', fps: 6, frames: [
      { rect: [0, 362, 362, 362], hand: [82, 144], angle: 0, lead: 'left' },
      { rect: [362, 362, 362, 362], hand: [82, 144], angle: 0, lead: 'left', passing: true },
      { rect: [0, 362, 362, 362], hand: [82, 144], angle: 0, lead: 'right', mirrorLower: true },
      { rect: [362, 362, 362, 362], hand: [82, 144], angle: 0, lead: 'right', passing: true, mirrorLower: true }
    ] },
    { name: 'run', label: '달리기', fps: 8, frames: [
      { rect: [0, 700, 362, 362], root: [181, 340], hand: [70, 158], angle: 0, lead: 'left' },
      { rect: [362, 700, 362, 362], root: [181, 340], hand: [84, 158], angle: 0, lead: 'left', passing: true },
      { rect: [0, 700, 362, 362], root: [181, 340], hand: [70, 158], angle: 0, lead: 'right', mirrorLower: true },
      { rect: [362, 700, 362, 362], root: [181, 340], hand: [84, 158], angle: 0, lead: 'right', passing: true, mirrorLower: true }
    ] }
  ]
};
