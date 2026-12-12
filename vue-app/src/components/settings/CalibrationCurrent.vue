<template>
  <SettingCard :title="$t('calibration.current.title')" class="l-align">
    <template #icon>
      <Icon icon="fa-solid fa-compass"></Icon>
    </template>

    <template #action>
      <button
        class="btn-std-resp bold"
        :title="$t('calibration.current.btnDscr')"
        @click="resetCalibration($event)"
      >
        {{ $t('commons.reset') }}
      </button>
    </template>

    <template #content>
      <p class="txt-dark normal">{{ $t('calibration.current.dscr') }}</p>

      <div class="flex-cst gap-half current-cal">
        <div class="border-box flex-csp gap-one flex-grow current-cal-pos">
          <span class="small txt-dark no-wrap">Position 1:</span>
          <span class="no-wrap r-align" :title="'Pos 1. ' + axisLabel"
            >{{ cal.a1 }}°</span
          >
          <span class="no-wrap r-align" :title="'Pos 1. ' + $t('calibration.voltage.adc') + ' (' + $t('calibration.voltage.rotor') + ': ' + (cal.u1 * settingsStore.dividerFactorOf(props.axis)).toFixed(3) + ' V)'"
            >{{ cal.u1 }} V</span
          >
        </div>

        <div class="border-box flex-csp gap-one flex-grow current-cal-pos">
          <span class="small txt-dark no-wrap">Position 2:</span>
          <span class="no-wrap r-align" :title="'Pos 2. ' + axisLabel"
            >{{ cal.a2 }}°</span
          >
          <span class="no-wrap r-align" :title="'Pos 2. ' + $t('calibration.voltage.adc') + ' (' + $t('calibration.voltage.rotor') + ': ' + (cal.u2 * settingsStore.dividerFactorOf(props.axis)).toFixed(3) + ' V)'"
            >{{ cal.u2 }} V</span
          >
        </div>
      </div>

      <p class="small txt-dark">
        {{ $t('calibration.current.direction') }}:
        <span>{{ cal.inverted ? $t('calibration.current.inverted') : $t('calibration.current.normal') }}</span>
      </p>
    </template>
  </SettingCard>
</template>

<script setup>
import SettingCard from '@/components/settings/SettingCard.vue';

import { computed } from 'vue';
import { useI18n } from "vue-i18n";
const { t } = useI18n();

import { useUmbrellaStore } from '@/stores/umbrella';
import { useSettingsStore } from '@/stores/settings';
const umbrellaStore = useUmbrellaStore();
const settingsStore = useSettingsStore();

const props = defineProps({
  axis: { type: String, default: 'az' }   // 'az' or 'el'
});

const cal = computed(() => settingsStore.calibrationOf(props.axis));
const axisLabel = computed(() => t(props.axis === 'el' ? 'commons.elevation' : 'commons.azimut'));

// Default calibration (a1, u1, a2, u2) of each axis
const defaults = {
  az: [0.0, 0.0333, 450, 2.7333],
  el: [0.0, 0.0, 90, 1.5]
};

function resetCalibration(event) {
  if (confirm(t('calibration.current.confirmMessage'))) {
    umbrellaStore.sendCalibration(...defaults[props.axis], props.axis);
  }
}
</script>

<style lang="scss" scoped>
/* Current Calibration */
.current-cal {
  flex-wrap: wrap;
  flex-shrink: 1;
}

.current-cal-pos {
  flex-basis: 48%;
  flex-shrink: 1;

  span {
    flex-grow: 1;
    flex-basis: 0;
    cursor: help;
  }

  span:first-child {
    flex-grow: 0;
    flex-basis: 5em;
    cursor: default;
  }
}
</style>
