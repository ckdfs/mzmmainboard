# SPEC Phase 03: DAC 1 kHz Sine Output on PA4

## Objective
- Output stable `1 kHz` sine wave from DAC channel on `PA4`.

## Scope
- DAC peripheral init.
- Timer-triggered DAC update.
- Lookup-table based sine generator.

## Functional Requirements
- Output pin: `PA4`.
- Frequency target: `1 kHz` +/- `1%`.
- Amplitude and DC offset configurable (safe default: mid-scale centered).
- Update mode:
- timer trigger + DMA preferred
- CPU polling fallback allowed only for initial bring-up

## Interfaces
- `dac_sine_init(const dac_sine_cfg_t* cfg)`
- `dac_sine_start()`
- `dac_sine_set_freq(float hz)`
- `dac_sine_set_amp_offset(float amp, float offset)`

## Test Procedure
1. Probe `PA4` with oscilloscope.
2. Verify frequency, waveform continuity, and clipping behavior.
3. Check interaction with ADC/FFT task under concurrent run.

## Acceptance Criteria
- Measured output is sinusoidal and frequency in tolerance.
- No obvious discontinuity/glitch under continuous operation.
- CPU load remains within budget when ADC+DSP are active.

## Exit Checklist
- [ ] 1 kHz sine present on PA4
- [ ] Frequency tolerance met
- [ ] Concurrency with DSP path validated
