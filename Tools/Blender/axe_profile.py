"""Shared cutting arc for mesh authoring and gameplay markers (Blender X/Z)."""

PROFILE = ((.024, .590), (.065, .598), (.107, .619), (.150, .660),
           (.168, .620), (.181, .565), (.185, .510), (.178, .455),
           (.161, .410), (.144, .380), (.120, .421), (.095, .451),
           (.072, .487), (.045, .505), (.020, .506))


def profile(config):
    peak = -config['grip_to_butt_m'] + config['overall_length_m']
    center = peak - config['blade_height_m'] / 2
    return [(x * config['head_width_m'] / .24,
             center + (z - .52) * config['blade_height_m'] / .28)
            for x, z in PROFILE]


def cutting_edge_gltf(config):
    # Blender +Z becomes glTF +Y. Mid-thickness markers, ordered along the edge.
    return [(x, z, 0.) for x, z in profile(config)[3:10]]
