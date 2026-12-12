<template>
  <SettingCard :title="axisTitle('settings.reverseDelay.title')">
    <template #icon>
      <Icon icon="fa-solid fa-hourglass-half"></Icon>
    </template>

    <template #content>
      <p class="txt-dark">
        {{ $t('settings.reverseDelay.dscr') }}
      </p>

      <div class="flex-vst gap-half border-box">
        <label :for="'reverse-delay-' + props.axis" class="small txt-dark">
          {{
            $t('settings.reverseDelay.label', {
              min: settingsStore.reverseDelayMin / 1000,
              max: settingsStore.reverseDelayMax / 1000
            })
          }}
        </label>
        <div class="custom-delay">
          <input
            v-model.number="newDelaySec"
            :id="'reverse-delay-' + props.axis"
            class="input-std-resp"
            :class="{ 'red-outline': !isNewDelayValid }"
            type="number"
            step="0.1"
            :min="settingsStore.reverseDelayMin / 1000"
            :max="settingsStore.reverseDelayMax / 1000"
            :disabled="settingsStore.isLockedByElse"
            @keyup.enter="apply()"
          />
          <button
            class="btn-std-resp bold"
            :title="$t('settings.reverseDelay.btnDscr')"
            :disabled="
              settingsStore.isLockedByElse ||
              !isNewDelayValid ||
              newDelayMs === storedDelay
            "
            @click="apply()"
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

const storedDelay = computed(() => settingsStore.axisSetting(props.axis, 'reverseDelay'));

// Delay is entered in seconds, stored on the controller in ms
const newDelaySec = ref(storedDelay.value / 1000);
const newDelayMs = computed(() =>
  typeof newDelaySec.value === 'number' ? Math.round(newDelaySec.value * 1000) : NaN
);
const isNewDelayValid = computed(() => settingsStore.isValidReverseDelay(newDelayMs.value));

function apply() {
  settingsStore.setReverseDelay(newDelayMs.value, props.axis);
}

// Follow the delay set on the controller
watch(
  () => storedDelay.value,
  (delay) => {
    newDelaySec.value = delay / 1000;
  }
);
</script>

<style lang="scss" scoped>
.custom-delay {
  display: grid;
  grid-template-columns: 1fr auto;
  gap: 0.5em;
}
</style>
