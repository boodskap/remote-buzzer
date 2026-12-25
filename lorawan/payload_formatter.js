// Payload formatter for every sensor that speaks sensor_link.h, for The Things Stack and
// ChirpStack 4.
// The Things Stack: End device > Payload formatters > Custom JavaScript formatter, for both
// uplink and downlink. ChirpStack: Device profile > Codec > JavaScript functions.
//
// Settings can be sent to a sensor as JSON, one or more at a time:
//   {"period_minutes": 15}
//   {"empty_mm": 1300, "full_mm": 300}     or any other setting the sensor has
//   {"link": "receiver"}                   go back to the home receiver

// The same codes as in sensor_link.h: name, suffix, decimals, and whether it is a yes or no
var VALUES = {
  1: ["distance", "_mm", 0], 2: ["level", "_percent", 1], 3: ["volume", "_litres", 0], 4: ["temperature", "_c", 1],
  5: ["humidity", "_percent", 1], 6: ["air_pressure", "_hpa", 1], 7: ["weight", "_kg", 3], 8: ["voltage", "_mv", 0],
  9: ["current", "_ma", 0], 10: ["power", "_w", 1], 11: ["energy", "_kwh", 3], 12: ["flow", "_lpm", 2], 13: ["count", "", 0],
  14: ["open", "", 0, true], 15: ["leak", "", 0, true], 16: ["motion", "", 0, true], 17: ["running", "", 0, true],
  18: ["light", "_lux", 0], 19: ["co2", "_ppm", 0], 20: ["pm2_5", "", 1], 21: ["soil_moisture", "_percent", 1], 22: ["ph", "", 2],
  23: ["dissolved_solids", "_ppm", 0], 24: ["rain", "_mm", 1], 25: ["liquid_pressure", "_kpa", 1],
  26: ["running_dry", "", 0, true], 27: ["left_on", "", 0, true], 28: ["run_time", "_min", 0], 29: ["needs_water", "", 0, true],
  30: ["used_24h", "_litres", 0], 31: ["total", "_litres", 0], 32: ["days_left", "", 0], 33: ["gas_left", "_kg", 3],
  34: ["freezer_temperature", "_c", 1], 35: ["warmest", "_c", 1], 36: ["warm", "_min", 0], 37: ["alarm", "", 0, true],
  38: ["uv_index", "", 1], 39: ["wind_speed", "_kmh", 1], 40: ["wind_gust", "_kmh", 1], 41: ["wind_direction", "_degrees", 0], 42: ["noise", "_db", 1],
  43: ["noise_peak", "_db", 1], 44: ["lightning_distance", "_km", 0], 45: ["mains_on", "", 0, true], 46: ["power_cut", "", 0, true],
  47: ["outage", "_min", 0], 48: ["called", "", 0, true], 49: ["full", "", 0, true], 50: ["finished", "", 0, true], 51: ["missed", "", 0, true],
  52: ["disturbed", "", 0, true], 53: ["left_open", "", 0, true], 54: ["water_high", "", 0, true], 55: ["water_low", "", 0, true],
  56: ["refill", "", 0, true], 57: ["mould_risk", "", 0, true], 58: ["stuffy", "", 0, true], 59: ["arrived", "", 0, true],
  60: ["presence", "", 0, true], 61: ["vehicle", "", 0, true], 62: ["hot_water", "", 0, true], 63: ["watering", "", 0, true],
  64: ["water_given", "_ml", 0], 65: ["cooling", "_c", 1], 66: ["rain_24h", "_mm", 1], 67: ["rain_rate", "_mmh", 1], 68: ["pm1", "", 1],
  69: ["pm10", "", 1], 70: ["energy_today", "_kwh", 3], 71: ["latitude", "", 5], 72: ["longitude", "", 5], 73: ["signal_noise", "_db", 0],
  74: ["gas", "_lel_percent", 1], 75: ["gas_leak", "", 0, true], 76: ["smoke", "", 0, true], 77: ["co", "_ppm", 0], 78: ["co_alarm", "", 0, true], 79: ["fallen", "", 0, true], 80: ["pulse", "_bpm", 0], 81: ["oxygen", "_percent", 1], 82: ["breathing", "_per_min", 1], 83: ["in_bed", "", 0, true], 84: ["switched_on", "", 0, true], 85: ["sensor_fault", "", 0, true], 86: ["photos", "", 0]
};
var SETTINGS = {
  period_s: [1, 60, 43200], empty_mm: [2, 31, 10000], full_mm: [3, 30, 9999], capacity_litres: [4, 1, 1000000],
  offset: [5, -1000000, 1000000], scale_per_mille: [6, 1, 1000000], threshold: [7, -1000000, 1000000],
  buzzer: [8, 0, 1], normal_ma: [9, 0, 100000], dry_percent: [10, 10, 95], max_run_min: [11, 1, 1440], dry_mv: [12, 0, 3300],
  wet_mv: [13, 0, 3300], quiet_minutes: [14, 20, 720], run_litres: [15, 10, 100000], empty_weight_g: [16, 1000, 60000],
  full_gas_g: [17, 500, 50000], pulses_per_kwh: [18, 0, 100000], mains_volts: [19, 100, 480], clamp_1_percent: [20, 1, 200],
  clamp_2_percent: [21, 1, 200], clamp_3_percent: [22, 1, 200],
  fridge_high_c: [23, -30, 30], fridge_low_c: [24, -30, 30], freezer_high_c: [25, -40, 10], alarm_delay_min: [26, 1, 720],
  door_delay_min: [27, 0, 120],
  rain_um_per_tip: [28, 50, 2000], wind_mm_per_turn: [29, 100, 20000], height_m: [30, 0, 6000], co2_high_ppm: [31, 400, 5000], hold_min: [32, 1, 240],
  empty_container_g: [33, 0, 100000], full_container_g: [34, 100, 200000], refill_g: [35, 0, 100000], expected_hours: [36, 1, 72], hot_c: [37, 30, 80],
  high_c: [38, -40, 125], low_c: [39, -40, 125], least_cooling_c: [40, 1, 25], sensitivity: [41, 1, 10], low_mv: [42, 0, 100000],
  low_kpa: [43, 0, 2000], high_ppm: [44, 0, 5000], water_seconds: [45, 1, 3600], water_below_percent: [46, 0, 100], still_min: [47, 1, 60],
  switch_on: [48, 0, 1], high_gas_percent: [49, 1, 50], high_co_ppm: [50, 10, 400], low_pulse: [51, 20, 200], high_pulse: [52, 40, 250], low_oxygen_percent: [53, 50, 100]
};

// Reads a code and its value, 7 bits at a time, from b at position i. Returns null if it is cut off.
function readItem(b, i) {
  var code = b[i++];
  var v = 0;
  for (var k = 1; ; k *= 128) {
    if (i >= b.length || k > 268435456) return null;
    v += (b[i] & 127) * k;
    if (b[i++] < 128) break;
  }
  return { code: code, value: v % 2 === 1 ? -(v + 1) / 2 : v / 2, next: i };
}

function writeItem(bytes, code, value) {
  bytes.push(code);
  var v = value < 0 ? -value * 2 - 1 : value * 2;
  while (v >= 128) {
    bytes.push((v % 128) + 128);
    v = Math.floor(v / 128);
  }
  bytes.push(v);
}

function decodeUplink(input) {
  var b = input.bytes;
  if (b.length < 4 || b[0] !== 1) return { errors: ["Not a message of these sensors"] };
  var data = {};
  var seen = {};
  for (var i = 4; i < b.length; ) {
    var item = readItem(b, i);
    if (!item) return { errors: ["The message is cut off"] };
    i = item.next;
    var kind = VALUES[item.code] || ["value_" + item.code, "", 0];
    seen[item.code] = (seen[item.code] || 0) + 1;
    var name = kind[0] + (seen[item.code] > 1 ? "_" + seen[item.code] : "") + kind[1];
    data[name] = kind[3] ? item.value !== 0 : item.value / Math.pow(10, kind[2]);
  }
  var battery = b[2] + b[3] * 256;
  if (battery > 0) {
    data.battery_mv = battery;
    data.charging = (b[1] & 1) !== 0;
    data.battery_low = (b[1] & 2) !== 0;
  }
  return { data: data };
}

function encodeDownlink(input) {
  var links = { receiver: 2, lorawan: 1 };
  var bytes = [0];
  var errors = [];
  for (var name in input.data) {
    var value = input.data[name];
    if (name === "link") {
      if (links[value]) bytes[0] = links[value];
      else errors.push('link must be "receiver" or "lorawan"');
      continue;
    }
    if (name === "period_minutes") {
      name = "period_s";
      value = value * 60;
    }
    var kind = SETTINGS[name];
    value = Number(value);
    if (!kind) errors.push("There is no setting called " + name);
    else if (Math.floor(value) !== value || value < kind[1] || value > kind[2]) errors.push(name + " must be a whole number from " + kind[1] + " to " + kind[2]);
    else writeItem(bytes, kind[0], value);
  }
  if (errors.length === 0 && bytes.length === 1 && bytes[0] === 0) errors.push("There is nothing to send");
  if (errors.length > 0) return { bytes: [], errors: errors };
  return { bytes: bytes, fPort: 1 };
}

function decodeDownlink(input) {
  var b = input.bytes;
  var data = {};
  if (b[0] === 1) data.link = "lorawan";
  if (b[0] === 2) data.link = "receiver";
  for (var i = 1; i < b.length; ) {
    var item = readItem(b, i);
    if (!item) return { errors: ["The message is cut off"] };
    i = item.next;
    var name = "setting_" + item.code;
    for (var known in SETTINGS) if (SETTINGS[known][0] === item.code) name = known;
    data[name] = item.value;
  }
  return { data: data };
}
