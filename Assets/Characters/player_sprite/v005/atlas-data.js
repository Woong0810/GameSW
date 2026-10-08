// Coordinates measured from the selected PNGs, not the requested generation size.
// Each move frame is a distinct source rectangle: no mirrored/reused half-cycle.
window.PLAYER_SPRITE = {
  version: 5,
  integratedInGame: false,
  direction: 'front_right_three_quarter',
  weaponBakedForPoseReview: true,
  previewCell: [96, 96],
  previewRoot: [48, 90],
  clips: [
    {
      name: 'idle', label: '대기', fps: 3,
      source: { image: 'idle_atlas.png', width: 1254, height: 1254, alphaCutoff: 128, previewScale: 0.140625 },
      frames: [
        { rect: [100, 0, 512, 627], root: [210, 598] },
        { rect: [727, 0, 512, 627], root: [210, 598] },
        { rect: [100, 627, 512, 627], root: [210, 598] },
        { rect: [727, 627, 512, 627], root: [210, 598] }
      ]
    },
    {
      name: 'move', label: '이동', fps: 8,
      source: { image: 'move_atlas.png', width: 1536, height: 1024, alphaCutoff: 128, previewScale: 0.1875 },
      frames: [
        { rect: [0, 0, 384, 512], root: [181, 485] },
        { rect: [384, 0, 384, 512], root: [187, 487] },
        { rect: [768, 0, 384, 512], root: [186, 487] },
        { rect: [1152, 0, 384, 512], root: [189, 487] },
        { rect: [0, 512, 384, 512], root: [196, 460] },
        { rect: [384, 512, 384, 512], root: [209, 464] },
        { rect: [768, 512, 384, 512], root: [196, 469] },
        { rect: [1152, 512, 384, 512], root: [194, 469] }
      ]
    }
  ]
};
