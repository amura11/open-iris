<script lang="ts">
    import { untrack } from 'svelte';
    import type { ScreenButton, PendingButtonAssignment } from '@model/configurator-types.ts';
    import { configuratorStore } from '@stores/configurator-store.svelte.ts';
    import ButtonAssignmentEditor from './ButtonAssignmentEditor.svelte';

    interface Props {
        button:          ScreenButton;
        onSaveComplete:  () => void;
        onCancel:        () => void;
    }

    let { button, onSaveComplete, onCancel }: Props = $props();

    // svelte-ignore state_referenced_locally — intentional snapshot; $effect below re-syncs on button change
    let pendingLabel = $state(button.label);
    let editorKey    = $state(0);

    let committedAssignment = $derived(button.assignment ?? null);

    // svelte-ignore state_referenced_locally
    let previousButtonId = button.id;

    $effect(() => {
        const currentButtonId = button.id;

        if (currentButtonId === previousButtonId) {
            return;
        }

        previousButtonId = currentButtonId;
        pendingLabel     = untrack(() => button.label);
        editorKey        = 0;
    });

    function handleSave(pendingAssignment: PendingButtonAssignment | null) {
        const trimmedLabel = pendingLabel.trim();
        const labelToSave  = trimmedLabel || button.label;

        if (pendingAssignment !== null) {
            if (pendingAssignment.kind === 'single_action') {
                configuratorStore.assignScreenButtonAction(button.id, pendingAssignment.step);
            } else if (pendingAssignment.kind === 'anonymous_sequence') {
                configuratorStore.assignScreenButtonAnonymousSequence(button.id, pendingAssignment.steps, pendingAssignment.name, pendingAssignment.delayMs);
            } else if (pendingAssignment.kind === 'named_sequence') {
                configuratorStore.assignScreenButtonNamedSequence(button.id, pendingAssignment.sequenceId);
            }
        }

        if (labelToSave !== button.label) {
            const activeState = configuratorStore.selectedState;
            configuratorStore.updateState({
                ...activeState,
                screenButtons: activeState.screenButtons.map(b =>
                    b.id === button.id ? { ...b, label: labelToSave } : b
                ),
            });
        }

        onSaveComplete();
    }
</script>

{#snippet labelInput()}
    <div class="flex flex-col gap-1">
        <label class="text-xs text-surface-500-400 uppercase tracking-wider">Label</label>
        <input class="input" bind:value={pendingLabel} />
    </div>
{/snippet}

<ButtonAssignmentEditor
    currentAssignment={committedAssignment}
    resetKey={`${button.id}-${editorKey}`}
    header={labelInput}
    onSave={handleSave}
    onCancel={onCancel}
/>
