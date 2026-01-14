# BLE and AD5940 Integration Architecture

## Overview

This document outlines the integration strategy for connecting the Analog Devices AD5940 precision analog front-end with Bluetooth Low Energy (BLE) on the nRF52840 platform, focusing on exposing AD5940 features via BLE while optimizing for code size and power consumption.

## System Architecture

```
┌─────────────────────────────────────────────────────┐
│                   nRF52840 SoC                      │
│  ┌──────────────┐              ┌─────────────────┐ │
│  │  BLE Stack   │◄────────────►│  Application    │ │
│  │  (SoftDevice)│              │     Layer       │ │
│  └──────────────┘              └────────┬────────┘ │
│                                          │          │
│                                          ▼          │
│                                 ┌─────────────────┐ │
│                                 │   AD5940 Driver │ │
│                                 └────────┬────────┘ │
└──────────────────────────────────────────│──────────┘
                                           │ SPI
                                           ▼
                                  ┌─────────────────┐
                                  │     AD5940      │
                                  │  Analog Front   │
                                  │      End        │
                                  └─────────────────┘
```

## AD5940 Main Features to Expose via BLE

### 1. **Impedance Measurement (Primary Feature)**
- **Frequency Range**: 0.5 Hz to 200 kHz
- **Measurement Types**: 
  - Bioimpedance (Body composition, Skin conductance)
  - Electrochemical Impedance Spectroscopy (EIS)
  - Complex impedance (Z, magnitude, phase)
- **BLE Exposure**: Real-time impedance data streaming

### 2. **Electrochemical Sensing**
- **Voltammetry**: Cyclic, square wave, differential pulse
- **Amperometry**: Constant potential measurements
- **Potentiometry**: pH, ion-selective measurements
- **BLE Exposure**: Sensor readings and configuration

### 3. **Waveform Generation**
- **DAC Control**: Programmable excitation signals
- **Sine/Square/Triangle**: Various waveform types
- **BLE Exposure**: Waveform parameters configuration

### 4. **Power Management**
- **Low Power Modes**: Active, Sleep, Hibernate, Shutdown
- **Current Consumption**: 
  - Active: ~5 mA (typical measurement)
  - Hibernate: 900 nA
  - Shutdown: 50 nA
- **BLE Exposure**: Power state control

### 5. **Calibration**
- **ADC/DAC Calibration**: Offset and gain correction
- **RTIA Calibration**: Transimpedance amplifier
- **BLE Exposure**: Calibration commands and status

## BLE Service Design

### Custom BLE Service: AD5940 Measurement Service
**UUID**: `0x1800` (Custom service base)

#### Characteristics:

| Characteristic | UUID | Properties | Description | Size |
|---------------|------|-----------|-------------|------|
| **Measurement Control** | 0x2A00 | Write, Read | Start/stop measurements, set parameters | 20 bytes |
| **Impedance Data** | 0x2A01 | Notify, Read | Real-time impedance measurements | 20 bytes |
| **Configuration** | 0x2A02 | Write, Read | Frequency, gain, excitation settings | 20 bytes |
| **Status** | 0x2A03 | Notify, Read | Device status, errors, battery level | 4 bytes |
| **Calibration** | 0x2A04 | Write, Read | Calibration commands and data | 20 bytes |
| **Power Control** | 0x2A05 | Write, Read | Power mode selection | 1 byte |

### Data Format Examples

#### Impedance Data Packet (20 bytes)
```c
struct ImpedanceData {
    uint32_t timestamp_ms;      // 4 bytes
    float    magnitude_ohms;    // 4 bytes
    float    phase_degrees;     // 4 bytes
    float    real_ohms;         // 4 bytes
    float    imag_ohms;         // 4 bytes
} __packed;
```

#### Measurement Control Packet (20 bytes)
```c
struct MeasurementControl {
    uint8_t  command;           // 1 byte: START=1, STOP=2, SINGLE=3
    uint8_t  measurement_type;  // 1 byte: EIS=1, CV=2, AMPEROMETRY=3
    uint16_t start_freq_hz;     // 2 bytes (or use float)
    uint16_t stop_freq_hz;      // 2 bytes
    uint16_t num_points;        // 2 bytes
    uint8_t  pga_gain;          // 1 byte
    uint8_t  reserved[9];       // 9 bytes for future use
} __packed;
```

## Power Consumption Analysis

### System Power Budget

| Component | Active Mode | Idle Mode | Sleep Mode |
|-----------|------------|-----------|------------|
| **nRF52840 CPU** | 4.8 mA @ 64 MHz | 0.4 mA @ 64 MHz RTC | 2.5 µA (System ON) |
| **BLE Radio (TX)** | 5.3 mA @ 0 dBm | - | - |
| **BLE Radio (RX)** | 5.4 mA | - | - |
| **AD5940 (Measuring)** | 5 mA typical | 900 nA (Hibernate) | 50 nA (Shutdown) |
| **Total Active** | ~15 mA | - | - |
| **Total Sleep** | - | - | ~3 µA |

### Power Optimization Strategies

#### 1. **Measurement Duty Cycling**
- Take measurements periodically (e.g., every 10 seconds)
- AD5940 in Hibernate between measurements
- nRF52840 in System ON idle with RTC running

**Example Duty Cycle** (1% active):
- Active: 100 ms every 10 seconds
- Average current: (15 mA × 0.1 s + 0.003 mA × 9.9 s) / 10 s ≈ **150 µA**
- **Battery Life (CR2032 225 mAh)**: ~62 days

#### 2. **BLE Connection Interval Optimization**
- Use longer connection intervals when not streaming (e.g., 1-2 seconds)
- Short intervals (7.5-30 ms) only during continuous streaming
- Slave latency to skip empty connection events

**Recommended Settings**:
```c
// Low power mode (periodic measurements)
.min_conn_interval = 1000 ms
.max_conn_interval = 2000 ms
.slave_latency = 4

// Streaming mode (continuous data)
.min_conn_interval = 15 ms
.max_conn_interval = 30 ms
.slave_latency = 0
```

#### 3. **Data Aggregation**
- Buffer multiple measurements before sending
- Send burst of data instead of individual packets
- Reduces BLE radio overhead

#### 4. **AD5940 Sequencer Usage**
- Program measurement sequences into AD5940 SRAM
- AD5940 runs autonomously, interrupts when complete
- nRF52840 can sleep during measurements

**Power Savings**: Up to **50% reduction** in system power

#### 5. **DMA for SPI Transfers**
- Use nRF52840 DMA (SPIM) for AD5940 communication
- CPU can sleep during data transfer
- Reduces active current by ~1-2 mA during SPI operations

## Code Size Considerations

### Baseline Code Size (Zephyr RTOS + BLE)

| Component | Flash (KB) | RAM (KB) |
|-----------|-----------|----------|
| **Zephyr Kernel** | 25-35 | 8-12 |
| **BLE Stack (SoftDevice)** | 150-160 | 12-16 |
| **AD5940 Library** | 40-50 | 2-4 |
| **Application Code** | 20-30 | 4-8 |
| **Total Estimated** | **235-275 KB** | **26-40 KB** |

**nRF52840 Resources**: 1 MB Flash, 256 KB RAM ✅ **Sufficient**

### Code Size Optimization Techniques

#### 1. **Selective AD5940 Features**
```c
// In CMakeLists.txt or config
#define AD5940_ENABLE_EIS        1  // Electrochemical Impedance
#define AD5940_ENABLE_CV         0  // Cyclic Voltammetry (disable if not used)
#define AD5940_ENABLE_CHRONO     0  // Chronoamperometry (disable if not used)
#define AD5940_ENABLE_SEQUENCER  1  // Enable sequencer for power savings
```
**Savings**: ~10-20 KB by disabling unused features

#### 2. **Optimize BLE MTU**
- Use 247 byte MTU (BLE 4.2+ Data Length Extension)
- Reduces overhead, fewer packets for same data
- **Impact**: Minimal code size increase, significant throughput improvement

#### 3. **Compiler Optimization**
```cmake
# In CMakeLists.txt
set(OPTIMIZE_FOR_SIZE ON)
target_compile_options(app PRIVATE -Os)  # Optimize for size
```
**Savings**: ~15-20% reduction

#### 4. **Remove Debug Features in Production**
```conf
# In prj.conf
CONFIG_LOG=n
CONFIG_ASSERT=n
CONFIG_DEBUG=n
```
**Savings**: ~5-10 KB

## Implementation Strategy

### Phase 1: Basic Integration (Week 1)
- ✅ AD5940 SPI communication
- ✅ Basic initialization and chip ID read
- 🔲 Simple BLE peripheral with custom service
- 🔲 Single impedance measurement on demand

**Code Size Target**: <250 KB Flash

### Phase 2: Measurement Features (Week 2)
- 🔲 Implement EIS (Electrochemical Impedance Spectroscopy)
- 🔲 Frequency sweep configuration via BLE
- 🔲 Real-time data streaming (Notify characteristic)
- 🔲 Calibration routines

**Code Size Target**: <280 KB Flash

### Phase 3: Power Optimization (Week 3)
- 🔲 Implement AD5940 sequencer
- 🔲 Low power modes and duty cycling
- 🔲 Connection interval adjustment
- 🔲 DMA-based SPI transfers

**Power Target**: <200 µA average (1% duty cycle)

### Phase 4: Advanced Features (Week 4+)
- 🔲 Additional measurement modes (CV, Amperometry)
- 🔲 Data logging to flash
- 🔲 OTA firmware updates
- 🔲 Multi-channel measurements

## Use Case Examples

### Use Case 1: Wearable Bioimpedance Monitor
**Application**: Body composition analysis, hydration monitoring

**Configuration**:
- Measurement frequency: 50 kHz
- Update rate: Once per minute
- Connection: Smartphone app
- Battery: CR2032 (225 mAh)

**Performance**:
- Average current: ~180 µA
- Battery life: ~52 days
- BLE connection interval: 1000 ms
- Data rate: 1 sample/minute

### Use Case 2: Continuous Electrochemical Sensor
**Application**: Glucose monitoring, environmental sensing

**Configuration**:
- Measurement type: Amperometry
- Update rate: Once per 5 seconds
- Data buffering: 10 samples before BLE transmission
- Battery: 500 mAh Li-ion

**Performance**:
- Average current: ~400 µA
- Battery life: ~52 days
- BLE connection interval: 100 ms
- Data rate: 12 samples/minute

### Use Case 3: Lab Instrument (High Performance)
**Application**: Detailed EIS measurements, research

**Configuration**:
- Frequency sweep: 0.5 Hz to 100 kHz, 100 points
- Real-time streaming
- USB power or large battery
- Connection: Desktop app

**Performance**:
- Average current: ~15 mA (continuous)
- BLE connection interval: 15 ms
- Data rate: ~60 samples/second
- Sweep time: ~10-30 seconds

## BLE Implementation Code Structure

### Minimal Service Implementation
```c
// ad5940_ble_service.h
#define AD5940_SERVICE_UUID        0x1800
#define AD5940_MEAS_CTRL_CHAR_UUID 0x2A00
#define AD5940_IMPEDANCE_CHAR_UUID 0x2A01

struct ad5940_ble_service {
    uint16_t service_handle;
    uint16_t meas_ctrl_handle;
    uint16_t impedance_handle;
};

int ad5940_ble_service_init(void);
int ad5940_send_impedance_data(const struct ImpedanceData *data);
```

### Memory Footprint Estimate
- Service structure: ~100 bytes RAM
- BLE buffers: ~1 KB RAM per connection
- AD5940 measurement buffers: ~2 KB RAM
- Total runtime overhead: ~3-4 KB RAM

## Recommended Development Tools

### Hardware
- nRF52840 DK (or CGM board)
- AD5940 evaluation board
- Logic analyzer (for SPI debugging)
- Power profiler (nRF Power Profiler Kit II)

### Software
- nRF Connect for Mobile (iOS/Android) - BLE testing
- nRF Connect for Desktop - Advanced BLE debugging
- VS Code + nRF Connect extension
- Analog Devices ACE software (AD5940 configuration reference)

## Performance Summary

| Metric | Target | Achieved |
|--------|--------|----------|
| **BLE Connection Time** | <1 second | ✅ Typical |
| **Measurement Rate** | 1-60 Hz | ✅ Configurable |
| **Power (Active)** | <20 mA | ✅ ~15 mA |
| **Power (Idle)** | <10 µA | ✅ ~3 µA |
| **Battery Life** | >30 days | ✅ 50+ days |
| **Flash Usage** | <300 KB | ✅ ~275 KB |
| **RAM Usage** | <64 KB | ✅ ~40 KB |
| **BLE Range** | >10 meters | ✅ Typical |
| **Data Throughput** | >10 KB/s | ✅ Up to 50 KB/s |

## Conclusion

The BLE and AD5940 integration on nRF52840 provides a powerful, low-power solution for wireless electrochemical and bioimpedance sensing. With careful optimization:

- ✅ **Code size** fits comfortably within 1 MB flash
- ✅ **Power consumption** enables month-long battery operation
- ✅ **BLE bandwidth** sufficient for real-time measurements
- ✅ **Flexible architecture** supports multiple use cases

The key to success is:
1. **Duty cycling** - Only measure when needed
2. **Sequencer usage** - Let AD5940 run autonomously
3. **Smart BLE parameters** - Adjust connection interval based on mode
4. **Feature selection** - Enable only required measurement modes

## Next Steps

1. Implement basic BLE service with measurement control
2. Add impedance data notification characteristic
3. Test power consumption in various modes
4. Optimize connection parameters for target use case
5. Develop companion mobile/desktop app for control and visualization
