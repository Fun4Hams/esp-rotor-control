<template>
  <SettingCard :title="axisTitle('settings.pwm.title')">
    <template #icon>
      <Icon icon="fa-solid fa-wave-square"></Icon>
    </template>

    <template #action>
      <ToggleSwitch
        :toggle="usePWM"
        :disabled="settingsStore.isLockedByElse"
        @toggle="settingsStore.togglePWM(props.axis)"
      ></ToggleSwitch>
    </template>

    <template #content>
      <p class="txt-dark">
        {{ $t(props.axis === 'el' ? 'settings.pwm.elDscr' : 'settings.pwm.dscr') }}
      </p>

      <div v-if="usePWM" class="flex-vst gap-half border-box">
        <p class="txt-dark">{{ $t('settings.pwm.freqDscr') }}</p>

        <!-- Presets -->
        <div v-for="group in presets" :key="group.label">
          <span class="small txt-dark">{{ $t('settings.pwm.' + group.label) }}</span>
          <div class="presets">
            <button
              v-for="freq in group.freqs"
              :key="freq"
              class="btn-std-resp"
              :disabled="settingsStore.isLockedByElse || freq === pwmFreq"
              @click="settingsStore.setPWMFreq(freq, props.axis)"
            >
              {{ freq < 1000 ? `${freq} Hz` : `${freq / 1000} kHz` }}
            </button>
          </div>
        </div>

        <!-- Custom frequency -->
        <label :for="'pwm-freq-' + props.axis" class="small txt-dark">
          {{
            $t('settings.pwm.freqLabel', {
              min: settingsStore.pwmFreqMin,
              max: settingsStore.pwmFreqMax
            })
          }}
        </label>
        <div class="custom-freq">
          <input
            v-model.number="newFreq"
            :id="'pwm-freq-' + props.axis"
            class="input-std-resp"
            :class="{ 'red-outline': !isNewFreqValid }"
            type="number"
            step="1"
            :min="settingsStore.pwmFreqMin"
            :max="settingsStore.pwmFreqMax"
            :disabled="settingsStore.isLockedByElse"
            @keyup.enter="settingsStore.setPWMFreq(newFreq, props.axis)"
          />
          <button
            class="btn-std-resp bold"
            :title="$t('settings.pwm.freqBtnDscr')"
            :disabled="
              settingsStore.isLockedByElse ||
              !isNewFreqValid ||
              newFreq === pwmFreq
            "
            @click="settingsStore.setPWMFreq(newFreq, props.axis)"
          >
            <Icon icon="fa-solid fa-check"></Icon>&nbsp;{{ $t('commons.accept') }}
          </button>
        </div>
      </div>
    </template>
  </SettingCard>
</template>

<script setup>
import SettingCard from '@/components/settings/SettingCard.vue';
import ToggleSwitch from '@/components/ToggleSwitch.vue';
import { ref, computed, watch } from 'vue';
import { useI18n } from 'vue-i18n';
import { useSettingsStore } from '@/stores/settings';
const settingsStore = useSettingsStore();

const props = defineProps({
  axis: { type: String, default: 'az' }   // 'az' or 'el'
});

// Title names the axis once there is an elevation rotor
const { t } = useI18n();
function axisTitle(key) {
  if (!settingsStore.hasElevation) {
    return t(key);
  }
  return t(key) + ' (' + t(props.axis === 'el' ? 'commons.elevation' : 'commons.azimut') + ')';
}

const usePWM = computed(() => settingsStore.axisSetting(props.axis, 'usePWM'));
const pwmFreq = computed(() => settingsStore.axisSetting(props.axis, 'pwmFreq'));

// Typical PWM frequencies in Hz
const presets = [
  { label: 'groupSSR', freqs: [5, 10, 25] },
  { label: 'groupInverter', freqs: [2000, 4000, 8000, 16000] },
  { label: 'groupDC', freqs: [1000, 20000] }
];

// Custom frequency, follows the frequency set on the controller
const newFreq = ref(pwmFreq.value);
const isNewFreqValid = computed(() => settingsStore.isValidPWMFreq(newFreq.value));

watch(
  () => pwmFreq.value,
  (freq) => {
    newFreq.value = freq;
  }
);
</script>

<style lang="scss" scoped>
.presets {
  display: flex;
  flex-wrap: wrap;
  gap: 0.5em;
  margin-top: 0.3em;
}

.custom-freq {
  display: grid;
  grid-template-columns: 1fr auto;
  gap: 0.5em;
}
</style>
