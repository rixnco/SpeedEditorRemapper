// Example configurations: the same as tools/config-tool/examples/*.json
// (readable names are resolved when an example is loaded).

const examples = [
    {
        "description": "built-in config: CAM1..9 send Alt+1..9",
        "config": {
            "version": 1,
            "unmapped_passthrough_layers": [
                0,
                1,
                2,
                3,
                4,
                5,
                6,
                7,
                8,
                9
            ],
            "tap_hold_threshold": 200000,
            "macro_entry_duration": 2,
            "cam_led_blink": false,
            "mappings": [
                {
                    "source": "CAM1",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM1",
                    "target": "1",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "2",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "3",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM4",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM4",
                    "target": "4",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM5",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM5",
                    "target": "5",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM6",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM6",
                    "target": "6",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM7",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM7",
                    "target": "7",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM8",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM8",
                    "target": "8",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM9",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM9",
                    "target": "9",
                    "layers": [
                        0
                    ]
                }
            ],
            "macros": []
        }
    },
    {
        "description": "demo: layer 1 on SOURCE (F1..F3 on CAM1..3, LIVE O/WR LED, CAM blink), tap/hold on IN, Ctrl+C/Ctrl+V macro on CLOSE UP",
        "config": {
            "version": 1,
            "unmapped_passthrough_layers": [
                0,
                1,
                2,
                3,
                4,
                5,
                6,
                7,
                8,
                9
            ],
            "tap_hold_threshold": 200000,
            "macro_entry_duration": 2,
            "cam_led_blink": true,
            "mappings": [
                {
                    "source": "CAM1",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM1",
                    "target": "1",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "2",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "3",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM4",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM4",
                    "target": "4",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM5",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM5",
                    "target": "5",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM6",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM6",
                    "target": "6",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM7",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM7",
                    "target": "7",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM8",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM8",
                    "target": "8",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM9",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM9",
                    "target": "9",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "SOURCE",
                    "target": "Layer 1",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM1",
                    "target": "F1",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "F2",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "F3",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "Layer 1 active",
                    "target": "LED LIVE_OWR",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "IN",
                    "target": "I",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "IN",
                    "target": "LShift",
                    "layers": [
                        0
                    ],
                    "hold": true
                },
                {
                    "source": "CLOSE UP",
                    "target": "Macro 1",
                    "layers": [
                        0
                    ]
                }
            ],
            "macros": [
                [
                    [
                        "LCtrl",
                        "C"
                    ],
                    [
                        "LCtrl",
                        "V"
                    ]
                ]
            ]
        }
    },
    {
        "description": "demo, French AZERTY key names (kbd_layout fr): same config as the demo",
        "config": {
            "version": 1,
            "kbd_layout": "fr",
            "unmapped_passthrough_layers": [
                0,
                1,
                2,
                3,
                4,
                5,
                6,
                7,
                8,
                9
            ],
            "tap_hold_threshold": 200000,
            "macro_entry_duration": 2,
            "cam_led_blink": true,
            "mappings": [
                {
                    "source": "CAM1",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM1",
                    "target": "1 (&)",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "2 (\u00e9)",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "3 (\")",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM4",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM4",
                    "target": "4 (')",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM5",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM5",
                    "target": "5 (()",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM6",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM6",
                    "target": "6 (-)",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM7",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM7",
                    "target": "7 (\u00e8)",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM8",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM8",
                    "target": "8 (_)",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM9",
                    "target": "LAlt",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM9",
                    "target": "9 (\u00e7)",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "SOURCE",
                    "target": "Layer 1",
                    "layers": [
                        0
                    ]
                },
                {
                    "source": "CAM1",
                    "target": "F1",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "F2",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "F3",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "Layer 1 active",
                    "target": "LED LIVE_OWR",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "IN",
                    "target": "I",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "IN",
                    "target": "LShift",
                    "layers": [
                        0
                    ],
                    "hold": true
                },
                {
                    "source": "CLOSE UP",
                    "target": "Macro 1",
                    "layers": [
                        0
                    ]
                }
            ],
            "macros": [
                [
                    [
                        "LCtrl",
                        "C"
                    ],
                    [
                        "LCtrl",
                        "V"
                    ]
                ]
            ]
        }
    },
    {
        "description": "exclusive sticky layers: long press on CAMn switches to layer n alone (again: back to base), short press sends Alt+n, CAMn LED shows layer n",
        "config": {
            "version": 1,
            "unmapped_passthrough_layers": [
                0,
                1,
                2,
                3,
                4,
                5,
                6,
                7,
                8,
                9
            ],
            "tap_hold_threshold": 200000,
            "double_tap_window": 250000,
            "macro_entry_duration": 2,
            "cam_led_blink": false,
            "exclusive_sticky_layers": true,
            "mappings": [
                {
                    "source": "CAM1",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM1",
                    "target": "1",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM2",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM2",
                    "target": "2",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM3",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM3",
                    "target": "3",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM4",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM4",
                    "target": "4",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM5",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM5",
                    "target": "5",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM6",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM6",
                    "target": "6",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM7",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM7",
                    "target": "7",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM8",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM8",
                    "target": "8",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM9",
                    "target": "LAlt",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM9",
                    "target": "9",
                    "layers": [
                        0
                    ],
                    "tap": true
                },
                {
                    "source": "CAM1",
                    "target": "Layer 1",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM2",
                    "target": "Layer 2",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM3",
                    "target": "Layer 3",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM4",
                    "target": "Layer 4",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM5",
                    "target": "Layer 5",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM6",
                    "target": "Layer 6",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM7",
                    "target": "Layer 7",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM8",
                    "target": "Layer 8",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "CAM9",
                    "target": "Layer 9",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true,
                    "hold": true
                },
                {
                    "source": "Layer 1 active",
                    "target": "LED CAM1",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 2 active",
                    "target": "LED CAM2",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 3 active",
                    "target": "LED CAM3",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 4 active",
                    "target": "LED CAM4",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 5 active",
                    "target": "LED CAM5",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 6 active",
                    "target": "LED CAM6",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 7 active",
                    "target": "LED CAM7",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 8 active",
                    "target": "LED CAM8",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Layer 9 active",
                    "target": "LED CAM9",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                }
            ],
            "macros": []
        }
    },
    {
        "description": "media and mouse: AUDIO ONLY toggles layer 1 (jog wheel = volume, STOP PLAY = play/pause, IN/OUT = previous/next, CUT = mute), VIDEO ONLY layer 2 (jog wheel = mouse wheel, CAM1..3 = mouse buttons, TRIM/SLIP = pointer)",
        "config": {
            "version": 1,
            "unmapped_passthrough_layers": [
                0,
                1,
                2,
                3,
                4,
                5,
                6,
                7,
                8,
                9
            ],
            "unmapped_jog_passthrough_layers": [
                0,
                1,
                2,
                3,
                4,
                5,
                6,
                7,
                8,
                9
            ],
            "tap_hold_threshold": 200000,
            "double_tap_window": 250000,
            "macro_entry_duration": 2,
            "cam_led_blink": false,
            "exclusive_sticky_layers": true,
            "mappings": [
                {
                    "source": "AUDIO ONLY",
                    "target": "Layer 1",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true
                },
                {
                    "source": "Layer 1 active",
                    "target": "LED AUDIO_ONLY",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Jog wheel +",
                    "target": "Volume up",
                    "layers": [
                        1
                    ],
                    "scaling": 250
                },
                {
                    "source": "Jog wheel -",
                    "target": "Volume down",
                    "layers": [
                        1
                    ],
                    "scaling": 250
                },
                {
                    "source": "STOP PLAY",
                    "target": "Play/Pause",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "IN",
                    "target": "Previous track",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "OUT",
                    "target": "Next track",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "CUT",
                    "target": "Mute",
                    "layers": [
                        1
                    ]
                },
                {
                    "source": "VIDEO ONLY",
                    "target": "Layer 2",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ],
                    "sticky": true
                },
                {
                    "source": "Layer 2 active",
                    "target": "LED VIDEO_ONLY",
                    "layers": [
                        0,
                        1,
                        2,
                        3,
                        4,
                        5,
                        6,
                        7,
                        8,
                        9
                    ]
                },
                {
                    "source": "Jog wheel",
                    "target": "Mouse wheel",
                    "layers": [
                        2
                    ],
                    "scaling": 500
                },
                {
                    "source": "CAM1",
                    "target": "Mouse left",
                    "layers": [
                        2
                    ]
                },
                {
                    "source": "CAM2",
                    "target": "Mouse middle",
                    "layers": [
                        2
                    ]
                },
                {
                    "source": "CAM3",
                    "target": "Mouse right",
                    "layers": [
                        2
                    ]
                },
                {
                    "source": "TRIM IN",
                    "target": "Mouse X",
                    "layers": [
                        2
                    ],
                    "scaling": -500
                },
                {
                    "source": "TRIM OUT",
                    "target": "Mouse X",
                    "layers": [
                        2
                    ],
                    "scaling": 500
                },
                {
                    "source": "SLIP SRC",
                    "target": "Mouse Y",
                    "layers": [
                        2
                    ],
                    "scaling": -500
                },
                {
                    "source": "SLIP DEST",
                    "target": "Mouse Y",
                    "layers": [
                        2
                    ],
                    "scaling": 500
                }
            ],
            "macros": []
        }
    }
];

export default examples;
