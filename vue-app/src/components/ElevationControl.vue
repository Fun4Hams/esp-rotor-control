<template>
  <CardCollapsable id="elevation" :title="$t('elevation.title')">
    <template #icon><Icon icon="fa-solid fa-arrows-up-down"></Icon></template>

    <div class="flex-vst gap-one">
      <!-- Elevation gauge, side view: 0° horizontal, 90° zenith -->
      <div class="gauge-wrap">
        <svg
          ref="gauge"
          class="gauge"
          :class="{ interactive: isInteractive, locked: props.interactive && settingsStore.isRotationBlocked }"
          :viewBox="viewBox"
          @click="requestFromPointer"
          @mousemove="trackPointer"
          @mouseleave="requestAngle = null"
        >
          <!-- Range -->
          <path :d="arcPath(minAngle, maxAngle, R)" class="gauge-track" />
          <path :d="arcPath(minAngle, clamp(rotor.angle), R)" class="gauge-value" />

          <!-- Horizon -->
          <line :x1="CX - R - 8" :y1="CY" :x2="CX + R + 8" :y2="CY" class="gauge-horizon" />

          <!-- Ticks and labels -->
          <g v-for="tick in ticks" :key="tick">
            <line
              :x1="px(tick, R - 8)"
              :y1="py(tick, R - 8)"
              :x2="px(tick, R + 4)"
              :y2="py(tick, R + 4)"
              class="gauge-tick"
            />
            <text
              :x="px(tick, R + 16)"
              :y="py(tick, R + 16)"
              class="gauge-lbl no-select"
              dominant-baseline="middle"
              :class="{ 'gauge-lbl-enabled': isInteractive }"
              @click.stop="sendTarget(tick)"
            >
              {{ tick }}°
            </text>
          </g>

          <!-- Request needle (pointer) -->
          <line
            v-if="requestAngle !== null"
            :x1="CX"
            :y1="CY"
            :x2="px(requestAngle, R)"
            :y2="py(requestAngle, R)"
            class="gauge-request"
          />

          <!-- Target needle -->
          <line
            v-if="rotor.target !== null"
            :x1="CX"
            :y1="CY"
            :x2="px(clamp(rotor.target), R)"
            :y2="py(clamp(rotor.target), R)"
            class="gauge-target"
          />

          <!-- Needle -->
          <line
            :x1="CX"
            :y1="CY"
            :x2="px(clamp(rotor.angle), R - 4)"
            :y2="py(clamp(rotor.angle), R - 4)"
            class="gauge-needle"
          />
          <circle :cx="CX" :cy="CY" r="6" class="gauge-center" />
        </svg>

        <!-- Values -->
        <div class="gauge-values flex-vst gap-half">
          <div class="flex-vc">
            <span class="small txt-dark">{{ $t('compass.position') }}</span>
            <span class="large bold monospace">{{ rotorStore.elAngle1D }}°</span>
          </div>
          <div class="flex-vc">
            <span class="small txt-dark">{{ requestAngle !== null ? $t('compass.target') : $t('compass.targetPosition') }}</span>
            <span class="medium bold monospace">{{ targetLabel }}</span>
          </div>
          <div class="flex-vc rotation-lbl bold">
            <Icon v-if="rotor.rotation === 1" icon="fa-solid fa-arrow-up"></Icon>
            <Icon v-else-if="rotor.rotation === -1" icon="fa-solid fa-arrow-down"></Icon>
            <span v-else class="small">STOP</span>
          </div>
        </div>
      </div>

      <template v-if="props.interactive">
        <!-- Manual rotation -->
        <div class="flex-hc gap-one buttons-wrap">
          <button
            class="medium bold"
            :class="{ 'btn-pressed': isDownPressed }"
            :title="$t('elevation.downDscr')"
            @mousedown.prevent="move(-1)"
            @touchstart.prevent="move(-1)"
            @mouseup.prevent="stop()"
            @mouseleave.prevent="stopMouseLeave()"
            @touchend.prevent="stop()"
            @touchcancel.prevent="stop()"
            @keydown.space.prevent="moveKeyDown(-1)"
            @keyup.space.prevent="stopKeyDown()"
            :disabled="settingsStore.isRotationBlocked"
          >
            <Icon icon="fa-solid fa-arrow-down" />
          </button>

          <button
            class="medium bold"
            :title="$t('elevation.stopDscr')"
            @click.prevent="stop()"
            @keyup.space.prevent="stop()"
            :disabled="settingsStore.isLockedByElse"
          >
            Stop
          </button>

          <button
            class="medium bold"
            :class="{ 'btn-pressed': isUpPressed }"
            :title="$t('elevation.upDscr')"
            @mousedown.prevent="move(1)"
            @touchstart.prevent="move(1)"
            @mouseup.prevent="stop()"
            @mouseleave.prevent="stopMouseLeave()"
            @touchend.prevent="stop()"
            @touchcancel.prevent="stop()"
            @keydown.space.prevent="moveKeyDown(1)"
            @keyup.space.prevent="stopKeyDown()"
            :disabled="settingsStore.isRotationBlocked"
          >
            <Icon icon="fa-solid fa-arrow-up" />
          </button>
        </div>

        <!-- Go to elevation -->
        <ShakeOnToggle ref="gotoForm" class="goto">
          <input
            v-model.number="gotoAngle"
            class="input-std-resp"
            :class="{ 'red-outline': gotoAngle !== '' && !isGotoValid }"
            type="number"
            step="0.1"
            :min="minAngle"
            :max="maxAngle"
            :placeholder="$t('elevation.gotoPlaceholder', { min: minAngle, max: maxAngle })"
            :disabled="settingsStore.isRotationBlocked"
            @keyup.enter="gotoTarget()"
          />
          <button
            class="btn-std-resp bold"
            :title="$t('elevation.gotoDscr')"
            :disabled="settingsStore.isRotationBlocked || !isGotoValid"
            @click="gotoTarget()"
          >
            <Icon icon="fa-solid fa-play" />
          </button>
        </ShakeOnToggle>

        <!-- Speed, only with a speed output (PWM or DAC) -->
        <div v-if="hasSpeedControl" class="range-wrap">
          <input
            v-model.number="rotor.speed"
            id="el-speed"
            type="range"
            name="el-speed"
            min="0"
            max="100"
            step="10"
            :title="$t('elevation.speedDscr')"
            @change="umbrellaStore.sendElSpeed()"
            :disabled="settingsStore.isLockedByElse"
          />
          <div class="ticks flex-csp no-select">
            <div v-for="n in 11" class="no-select"></div>
          </div>
          <label class="xxlarge range-lbl r-align" for="el-speed">
            {{ rotor.speed ? rotor.speed : 1 }}<span class="smaller">&nbsp;%</span>
          </label>
        </div>
      </template>
    </div>
  </CardCollapsable>
</template>

<script setup>
import CardCollapsable from '@/components/CardCollapsable.vue';
import ShakeOnToggle from '@/components/ShakeOnToggle.vue';

import { ref, computed, watch } from 'vue';
import { useEventListener } from '@vueuse/core';

import { useUmbrellaStore } from '@/stores/umbrella';
import { useSettingsStore } from '@/stores/settings';
import { useRotorStore } from '@/stores/rotor';
import { useUIStore } from '@/stores/ui';

const umbrellaStore = useUmbrellaStore();
const settingsStore = useSettingsStore();
const rotorStore = useRotorStore();
const uiStore = useUIStore();

const props = defineProps({
  // Controls are shown (user may rotate)
  interactive: { type: Boolean, default: true }
});

const rotor = rotorStore.elRotor;
const minAngle = computed(() => settingsStore.settings.elMinAngle);
const maxAngle = computed(() => settingsStore.settings.elMaxAngle);
const isInteractive = computed(() => props.interactive && !settingsStore.isRotationBlocked);
const hasSpeedControl = computed(
  () => settingsStore.settings.elUsePWM || settingsStore.settings.elHasDAC
);

// Gauge geometry
// --------------
const CX = 130;
const CY = 140;
const R = 100;
const DEG = Math.PI / 180;

function px(angle, r) {
  return CX + Math.cos(angle * DEG) * r;
}

function py(angle, r) {
  return CY - Math.sin(angle * DEG) * r;
}

function clamp(angle) {
  return Math.min(Math.max(angle, minAngle.value), maxAngle.value);
}

// Arc from angle a to angle b (b > a), counterclockwise on screen
function arcPath(a, b, r) {
  if (b <= a) {
    return '';
  }
  const large = b - a > 180 ? 1 : 0;
  return `M ${px(a, r)} ${py(a, r)} A ${r} ${r} 0 ${large} 0 ${px(b, r)} ${py(b, r)}`;
}

// Fit the view to the range: bounding box of center, arc and labels
const viewBox = computed(() => {
  const r = R + 28;
  const xs = [CX - 12, CX + 12];
  const ys = [CY - 12, CY + 12];
  const angles = [minAngle.value, maxAngle.value];
  for (const a of [0, 90, 180]) {
    if (a > minAngle.value && a < maxAngle.value) {
      angles.push(a);
    }
  }
  for (const a of angles) {
    xs.push(px(a, r));
    ys.push(py(a, r));
  }
  const x0 = Math.min(...xs);
  const y0 = Math.min(...ys);
  return `${x0} ${y0} ${Math.max(...xs) - x0} ${Math.max(...ys) - y0}`;
});

// Labels every 30° within the range, plus both ends
const ticks = computed(() => {
  const list = [];
  for (let a = Math.ceil(minAngle.value / 30) * 30; a <= maxAngle.value; a += 30) {
    list.push(a);
  }
  if (!list.includes(minAngle.value) && list[0] - minAngle.value >= 10) {
    list.unshift(minAngle.value);
  }
  if (!list.includes(maxAngle.value) && maxAngle.value - list[list.length - 1] >= 10) {
    list.push(maxAngle.value);
  }
  return list;
});

const targetLabel = computed(() => {
  if (requestAngle.value !== null) {
    return requestAngle.value.toFixed(1) + '°';
  }
  return rotor.target === null ? '--' : String(rotor.target) + '°';
});

// Click / tap in the gauge -> rotate to that elevation
// ---------------------------------------------------
const gauge = ref(null);
const requestAngle = ref(null);

function pointerAngle(event) {
  const svg = gauge.value;
  const pt = svg.createSVGPoint();
  pt.x = event.clientX;
  pt.y = event.clientY;
  const p = pt.matrixTransform(svg.getScreenCTM().inverse());
  const angle = Math.atan2(CY - p.y, p.x - CX) / DEG;
  // Below the horizon on the left side -> continue beyond 180°
  const a = angle < -90 ? angle + 360 : angle;
  return Math.round(clamp(a) * 10) / 10;
}

function trackPointer(event) {
  requestAngle.value = isInteractive.value ? pointerAngle(event) : null;
}

function requestFromPointer(event) {
  if (isInteractive.value) {
    sendTarget(pointerAngle(event));
  }
}

function sendTarget(angle) {
  if (isInteractive.value) {
    umbrellaStore.sendElTarget(clamp(angle));
  }
}

// Go to elevation
// ---------------
const gotoAngle = ref('');
const gotoForm = ref(null);
const isGotoValid = computed(
  () =>
    typeof gotoAngle.value === 'number' &&
    gotoAngle.value >= minAngle.value &&
    gotoAngle.value <= maxAngle.value
);

function gotoTarget() {
  if (!isGotoValid.value) {
    gotoForm.value.shake();
    return;
  }
  sendTarget(gotoAngle.value);
  gotoAngle.value = '';
}

// Manual rotation, -1 DOWN, 1 UP
// ------------------------------
const isDownPressed = ref(false);
const isUpPressed = ref(false);

// Position was locked while a button is held: its release event never arrives
watch(
  () => settingsStore.isRotationBlocked,
  (blocked) => {
    if (blocked) {
      isDownPressed.value = false;
      isUpPressed.value = false;
    }
  }
);

function move(dir) {
  if (!settingsStore.isRotationBlocked) {
    umbrellaStore.sendElRotation(0);
    isDownPressed.value = dir < 0;
    isUpPressed.value = dir > 0;
    umbrellaStore.sendElRotation(dir);
  }
}

function stop() {
  if (!settingsStore.isLockedByElse) {
    isDownPressed.value = false;
    isUpPressed.value = false;
    umbrellaStore.sendElRotation(0);
  }
}

function stopMouseLeave() {
  if (isDownPressed.value || isUpPressed.value) {
    stop();
  }
}

let moveKeyIsDown = false;
function moveKeyDown(dir) {
  if (!moveKeyIsDown) {
    moveKeyIsDown = true;
    move(dir);
  }
}

function stopKeyDown() {
  moveKeyIsDown = false;
  stop();
}

// Page Up / Page Down keys: hold to move up / down
function isShortcutAllowed(event) {
  return (
    props.interactive &&
    uiStore.ui.kbscEnabled &&
    !settingsStore.isLockedByElse &&
    event.target.tagName !== 'INPUT'
  );
}

useEventListener(document, 'keydown', (event) => {
  if (!['PageUp', 'PageDown'].includes(event.key) || !isShortcutAllowed(event)) {
    return;
  }
  event.preventDefault();
  if (!event.repeat) {
    move(event.key === 'PageUp' ? 1 : -1);
  }
});

useEventListener(document, 'keyup', (event) => {
  if (['PageUp', 'PageDown'].includes(event.key) && isShortcutAllowed(event)) {
    stop();
  }
});
</script>

<style lang="scss" scoped>
.gauge-wrap {
  display: grid;
  grid-template-columns: minmax(0, 1fr) auto;
  align-items: center;
  gap: 1em;
}

.gauge {
  width: 100%;
  max-height: 14em;
}

.interactive {
  cursor: pointer;
}

.locked {
  cursor: not-allowed;
}

.gauge-track {
  fill: none;
  stroke: var(--compass-background-color);
  stroke-width: 14;
  stroke-linecap: round;
}

.gauge-value {
  fill: none;
  stroke: var(--compass-color);
  stroke-width: 6;
  stroke-linecap: round;
  transition: d 0.1s linear;
}

.gauge-horizon {
  stroke: var(--compass-cross-color);
  stroke-width: 2;
  stroke-dasharray: 4 4;
}

.gauge-tick {
  stroke: var(--compass-degrees-color);
  stroke-width: 2;
}

.gauge-lbl {
  fill: var(--compass-degrees-color);
  font-size: 13px;
  text-anchor: middle;
}

.gauge-lbl-enabled {
  cursor: pointer;

  &:hover {
    font-weight: bold;
  }
}

.gauge-needle {
  stroke: var(--compass-color);
  stroke-width: 5;
  stroke-linecap: round;
}

.gauge-target {
  stroke: var(--compass-color);
  stroke-width: 5;
  stroke-linecap: round;
  opacity: 0.3;
}

.gauge-request {
  stroke: var(--compass-req-needle-color);
  stroke-width: 3;
  stroke-linecap: round;
}

.gauge-center {
  fill: var(--compass-center-color);
  stroke: var(--compass-color);
  stroke-width: 2;
}

.gauge-values {
  min-width: 6em;
  text-align: center;
}

.rotation-lbl {
  min-height: 1.5em;
}

.buttons-wrap button {
  flex: 1 1 33%;
  padding-top: 0.5em;
  padding-bottom: 0.5em;
}

.goto {
  display: grid;
  grid-template-columns: 1fr auto;
  gap: 0.5em;
}
</style>
