<script lang="ts">
    import type { SequenceStep, BackToSingleContext, ButtonAssignment } from '@model/configurator-types.ts';
    import { configuratorStore } from '@stores/configurator-store.svelte.ts';
    import {
        SYSTEM_DEVICE_ID, SYSTEM_FN_NAVIGATE, SYSTEM_FN_PAUSE, SYSTEM_FN_POWER_OFF_ACTIVE,
    } from '@model/serialization.ts';
    import ActionPicker from '@components/action/ActionPicker.svelte';
    import SequenceActionEditor from '@components/action/SequenceActionEditor.svelte';

    interface Props {
        currentAssignment: ButtonAssignment | null;
        onAssignSingle:    (step: SequenceStep) => void;
        onAssignSequence:  (steps: SequenceStep[], name: string | undefined, delayMs: number) => void;
        onAssignNamed:     (sequenceId: number) => void;
    }

    let { currentAssignment, onAssignSingle, onAssignSequence, onAssignNamed }: Props = $props();

    // ── Initialization helpers ────────────────────────────────────────────────

    interface SequenceEditorSeed {
        mode:         'single' | 'sequence';
        steps:        SequenceStep[];
        name:         string;
        delayMs:      number;
        isNamed:      boolean;
        namedId:      number | null;
        hasBeenNamed: boolean;
    }

    const BLANK_SEED: SequenceEditorSeed = {
        mode: 'single', steps: [], name: '', delayMs: 200, isNamed: false, namedId: null, hasBeenNamed: false,
    };

    function resolveEditorSeed(assignment: ButtonAssignment | null): SequenceEditorSeed {
        if (assignment?.kind !== 'sequence') {
            return BLANK_SEED;
        }

        const sequence = configuratorStore.sequences.find(s => s.id === assignment.sequenceId);
        const isNamed  = sequence?.name !== undefined;
        const mode     = (isNamed || (sequence && sequence.steps.length > 1)) ? 'sequence' : 'single';

        return {
            mode,
            steps:        sequence?.steps ?? [],
            name:         sequence?.name ?? '',
            delayMs:      sequence?.delayMs ?? 200,
            isNamed,
            namedId:      isNamed ? assignment.sequenceId : null,
            hasBeenNamed: isNamed,
        };
    }

    function resolveSelectedKey(): string | undefined {
        if (currentAssignment?.kind === 'action') {
            const { deviceId, functionId } = currentAssignment;

            if (deviceId === SYSTEM_DEVICE_ID) {
                if (functionId === SYSTEM_FN_NAVIGATE) {
                    return 'system:navigate';
                }

                if (functionId === SYSTEM_FN_PAUSE) {
                    return 'system:pause';
                }

                return 'system:power_off_active';
            }

            const device = configuratorStore.devices.find(d => d.id === deviceId);
            const deviceFunction = device?.functions.find(f => f.id === functionId);

            if (device && deviceFunction) {
                return `device:${device.id}:${deviceFunction.id}`;
            }
        }

        if (currentAssignment?.kind === 'sequence') {
            const sequence = configuratorStore.sequences.find(s => s.id === currentAssignment.sequenceId);

            if (sequence?.name !== undefined) {
                return `named:${currentAssignment.sequenceId}`;
            }

            if (sequence && sequence.steps.length === 1) {
                const step = sequence.steps[0];

                if (step.kind === 'device') {
                    return `device:${step.device.id}:${step.deviceFunction.id}`;
                }

                if (step.kind === 'navigate') {
                    return 'system:navigate';
                }

                if (step.kind === 'pause') {
                    return 'system:pause';
                }

                return 'system:power_off_active';
            }
        }

        return undefined;
    }

    // ── Coordinator state ─────────────────────────────────────────────────────

    // svelte-ignore state_referenced_locally — intentional snapshot; mode transitions update editorSeed explicitly
    const initialSeed = resolveEditorSeed(currentAssignment);

    let mode        = $state<'single' | 'sequence'>(initialSeed.mode);
    let selectedKey = $state<string | undefined>(resolveSelectedKey());

    // Seed passed to SequenceActionEditor on mount.
    // Updated before each mode switch so the new SequenceActionEditor
    // instance mounts with the correct state.
    let editorSeed = $state<SequenceEditorSeed>(initialSeed);

    $effect(() => {
        if (currentAssignment === null) {
            mode        = 'single';
            selectedKey = undefined;
        }
    });

    // ── Mode transition handlers ──────────────────────────────────────────────

    function handleSingleSelect(step: SequenceStep) {
        if (step.kind === 'device') {
            selectedKey = `device:${step.device.id}:${step.deviceFunction.id}`;
        } else {
            selectedKey = `system:${step.kind}`;
        }
        onAssignSingle(step);
    }

    function handleSelectNamed(sequenceId: number) {
        const sequence = configuratorStore.sequences.find(s => s.id === sequenceId);

        editorSeed = {
            mode:         'sequence',
            steps:        sequence?.steps ?? [],
            name:         sequence?.name ?? '',
            delayMs:      sequence?.delayMs ?? 200,
            isNamed:      true,
            namedId:      sequenceId,
            hasBeenNamed: sequence?.name !== undefined,
        };

        mode = 'sequence';
        onAssignNamed(sequenceId);
    }

    function handleTurnIntoSequence() {
        const firstSteps: SequenceStep[] = [];

        if (currentAssignment?.kind === 'action') {
            const { deviceId, functionId, data } = currentAssignment;
            if (deviceId === SYSTEM_DEVICE_ID) {
                if (functionId === SYSTEM_FN_NAVIGATE) {
                    firstSteps.push({ kind: 'navigate', targetStateId: data });
                } else if (functionId === SYSTEM_FN_PAUSE) {
                    firstSteps.push({ kind: 'pause', durationMs: data });
                } else if (functionId === SYSTEM_FN_POWER_OFF_ACTIVE) {
                    firstSteps.push({ kind: 'power_off_active' });
                }
            } else {
                const device = configuratorStore.devices.find(d => d.id === deviceId);
                const deviceFunction = device?.functions.find(f => f.id === functionId);
                if (device && deviceFunction) {
                    firstSteps.push({ kind: 'device', device, deviceFunction });
                }
            }
        } else if (currentAssignment?.kind === 'sequence') {
            const sequence = configuratorStore.sequences.find(s => s.id === currentAssignment.sequenceId);

            if (sequence) {
                firstSteps.push(...sequence.steps);
            }
        }

        editorSeed = { mode: 'sequence', steps: firstSteps, name: '', delayMs: 200, isNamed: false, namedId: null, hasBeenNamed: false };

        mode = 'sequence';

        if (firstSteps.length > 0) {
            onAssignSequence(firstSteps, undefined, 200);
        }
    }

    function handleBackToSingle(context: BackToSingleContext) {
        if (context.kind === 'named') {
            selectedKey = `named:${context.namedSequenceId}`;
        } else if (context.firstStep !== null) {
            const step = context.firstStep;
            if (step.kind === 'device') {
                selectedKey = `device:${step.device.id}:${step.deviceFunction.id}`;
            } else {
                selectedKey = `system:${step.kind}`;
            }
            onAssignSingle(step);
        } else {
            selectedKey = undefined;
        }
        mode = 'single';
    }
</script>

{#if mode === 'single'}
    <div class="flex flex-col">
        <ActionPicker
            mode="single"
            {selectedKey}
            onSelect={handleSingleSelect}
            onSelectNamed={handleSelectNamed}
        />
        <div class="flex items-center border-t border-surface-200-800 mt-2 pt-2">
            <button class="btn btn-sm hover:preset-tonal" onclick={handleTurnIntoSequence}>
                + Turn into sequence
            </button>
        </div>
    </div>
{:else}
    <SequenceActionEditor
        initialSteps={editorSeed.steps}
        initialName={editorSeed.name}
        initialDelayMs={editorSeed.delayMs}
        initialIsNamed={editorSeed.isNamed}
        initialNamedId={editorSeed.namedId}
        initialHasBeenNamed={editorSeed.hasBeenNamed}
        {onAssignSequence}
        onBackToSingle={handleBackToSingle}
    />
{/if}
