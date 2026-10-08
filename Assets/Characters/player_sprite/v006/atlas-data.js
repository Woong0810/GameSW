// Rectangles and planted-foot baselines measured from the selected PNGs.
// Distinct source poses; no mirrored limbs or duplicated half-cycles.
window.PLAYER_SPRITE = {
  version: 6,
  integratedInGame: false,
  direction: 'front_right_three_quarter',
  referenceScope: 'small_front_side_back_only',
  weaponBakedForPoseReview: true,
  previewCell: [96, 96],
  previewRoot: [48, 90],
  clips: [
    {
      name: 'idle', label: '대기', fps: 3,
      source: { image: 'idle_atlas.png', width: 1254, height: 1254, alphaCutoff: 128, previewScale: 0.140625 },
      frames: [
        { rect: [100, 0, 512, 627], root: [210, 606] },
        { rect: [727, 0, 512, 627], root: [210, 606] },
        { rect: [100, 627, 512, 627], root: [210, 606] },
        { rect: [727, 627, 512, 627], root: [210, 606] }
      ]
    },
    {
      name: 'move', label: '이동', fps: 8,
      source: { image: 'move_atlas.png', width: 1536, height: 1024, alphaCutoff: 128, previewScale: 0.1875 },
      frames: [
        { rect: [0, 0, 384, 512], root: [181, 487] },
        { rect: [384, 0, 384, 512], root: [187, 487] },
        { rect: [768, 0, 384, 512], root: [186, 494] },
        { rect: [1152, 0, 384, 512], root: [189, 488] },
        { rect: [0, 512, 384, 512], root: [196, 464] },
        { rect: [384, 512, 384, 512], root: [209, 469] },
        { rect: [768, 512, 384, 512], root: [196, 478] },
        { rect: [1152, 512, 384, 512], root: [194, 472] }
      ]
    }
  ]
};
