# ZMK PAW32xx Resolution Cycle Behavior

A ZMK behavior that cycles the resolution (CPI) of a PAW32xx trackball through
a list of values on keypress. Built for
[zmk-driver-paw3222](https://github.com/black-trooper/zmk-driver-paw3222),
which is a Zephyr *input* driver and therefore does not implement the sensor
`attr_set` API that
[zmk-behavior-sensor-attr-cycle](https://github.com/george-norton/zmk-behavior-sensor-attr-cycle)
(from which this is adapted) depends on. This behavior calls the driver's
exported `paw32xx_set_resolution()` instead.

## Features

- Cycle forwards (`1`) or backwards (`-1`) through a list of CPI values.
- Optionally persists the selected value to flash and restores it at power on.
- Split-aware: `BEHAVIOR_LOCALITY_EVENT_SOURCE`, so it can target a sensor on
  either half of a split keyboard.

## Installation

Add to your `config/west.yml`:

```yaml
manifest:
  remotes:
    - name: gggw
      url-base: https://github.com/Good-Great-Grand-Wonderful
  projects:
    - name: zmk-behavior-paw32xx-res-cycle
      remote: gggw
      revision: main
```

## Usage

```dts
/ {
    behaviors {
        dpi_cycle: dpi_cycle {
            compatible = "zmk,behavior-paw32xx-res-cycle";
            #binding-cells = <1>;
            sensor_device = <&trackball>;
            values = <608 798 988 1216 1596>;
            persistent;
        };
    };
};
```

Then bind `&dpi_cycle 1` (next) or `&dpi_cycle (-1)` (previous) in your keymap.

The PAW3222 accepts 608-4826 CPI and truncates values to a multiple of 38 (its
register step).

### Properties

| Property        | Type    | Required | Description                                          |
| --------------- | ------- | -------- | ---------------------------------------------------- |
| `sensor_device` | phandle | yes      | The PAW32xx device to set the resolution on.          |
| `values`        | array   | yes      | CPI values to cycle through.                          |
| `persistent`    | boolean | no       | Persist the selection to flash (requires settings).   |
| `save_delay`    | int     | no       | Debounce in ms before saving to flash (default 2000). |
| `load_delay`    | int     | no       | Delay in ms before applying the restored value.       |

## Split keyboards

The behavior runs on whichever half the key is physically pressed on (ZMK
relays the invocation to the peripheral when needed). Verified against ZMK's
split transport in `app/src/split/central.c` / `app/src/behavior.c`. The rules
that follow from this:

- **A behavior can only target the sensor on the half its key is on.** Place
  the binding for each trackball on that trackball's half.
- **The behavior node must be enabled on both halves** - the central needs it
  to resolve locality before relaying, and the peripheral resolves the relayed
  name. Since `sensor_device` is required, point it at the local sensor on
  each half (a per-side devicetree override); instances on the "wrong" half
  are never invoked.
- **Node names must be 8 characters or fewer** (labels don't matter). The
  BLE split relay truncates behavior names to
  `ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN` (9 bytes including the terminator), and
  the peripheral's lookup of the truncated name fails.

Example for a split with one trackball per half, where the shared devicetree
defines the nodes and each half's `.dts` sets the phandle:

```dts
// shared .dts — no sensor_device here
/ {
    behaviors {
        dpi_cycle_left: dpi_cycle_l {
            compatible = "zmk,behavior-paw32xx-res-cycle";
            #binding-cells = <1>;
            values = <608 798 988 1216 1596>;
            persistent;
        };
        dpi_cycle_right: dpi_cycle_r { /* same */ };
    };
};

// left .dts
&dpi_cycle_left  { sensor_device = <&trackball_left>; };
&dpi_cycle_right { sensor_device = <&trackball_left>; }; // satisfies required phandle; never invoked here

// right .dts
&dpi_cycle_left  { sensor_device = <&trackball_right>; }; // satisfies required phandle; never invoked here
&dpi_cycle_right { sensor_device = <&trackball_right>; };
```

## Persistence

`persistent` requires the Zephyr settings subsystem (a storage partition and
`CONFIG_SETTINGS`, which ZMK BLE/Studio setups typically already have). Writes
are debounced by `save_delay` to limit flash wear while you tap through
values. Each half stores its own selection.
