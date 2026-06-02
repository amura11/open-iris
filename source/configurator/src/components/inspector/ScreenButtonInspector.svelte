<script lang="ts">
    import { untrack } from 'svelte';
    import type { ScreenButton, PendingButtonAssignment, SequenceId } from '@model/configurator-types.ts';
    import { configuratorStore } from '@stores/configurator-store.svelte.ts';
    import { stepToAssignment } from '@utils/wire-config-utils.ts';
    import ButtonAssignmentEditor from './ButtonAssignmentEditor.svelte';

    interface Props {
        button:          ScreenButton;
        onSaveComplete:  () => void;
        onCancel:        () => void;
    }

    let { button, onSaveComplete, onCancel }: Props = $props();

    // svelte-ignore state_referenced_locally — intentional snapshot; $effect below re-syncs on button change
    let pendingLabel = $state(button.label);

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
    });

    function handleSave(pendingAssignment: PendingButtonAssignment | null) {
        const trimmedLabel       = pendingLabel.trim();
        const labelToSave        = trimmedLabel || button.label;
        const activeState        = configuratorStore.selectedState;
        const previousAssignment = activeState.screenButtons.find(b => b.id === button.id)?.assignment ?? null;

        if (pendingAssignment === null) {
            if (labelToSave !== button.label) {
                configuratorStore.updateState({
                    ...activeState,
                    screenButtons: activeState.screenButtons.map(b =>
                        b.id === button.id ? { ...b, label: labelToSave } : b
                    ),
                });
            }
        } else if (pendingAssignment.kind === 'single_action') {
            configuratorStore.updateState({
                ...activeState,
                screenButtons: activeState.screenButtons.map(b =>
                    b.id === button.id ? { ...b, assignment: stepToAssignment(pendingAssignment.step), label: labelToSave } : b
                ),
            });

            if (previousAssignment?.kind === 'sequence') {
                configuratorStore.deleteAnonymousSequence(previousAssignment.sequenceId);
            }
        } else if (pendingAssignment.kind === 'anonymous_sequence') {
            let sequenceId: SequenceId;

            if (previousAssignment?.kind === 'sequence') {
                configuratorStore.updateSequence(previousAssignment.sequenceId, pendingAssignment.steps, pendingAssignment.name, pendingAssignment.delayMs);
                sequenceId = previousAssignment.sequenceId;
            } else {
                sequenceId = configuratorStore.addSequence(pendingAssignment.steps, pendingAssignment.name, pendingAssignment.delayMs);
            }

            configuratorStore.updateState({
                ...activeState,
                screenButtons: activeState.screenButtons.map(b =>
                    b.id === button.id ? { ...b, assignment: { kind: 'sequence' as const, sequenceId }, label: labelToSave } : b
                ),
            });
        } else if (pendingAssignment.kind === 'named_sequence') {
            configuratorStore.updateState({
                ...activeState,
                screenButtons: activeState.screenButtons.map(b =>
                    b.id === button.id ? { ...b, assignment: { kind: 'sequence' as const, sequenceId: pendingAssignment.sequenceId }, label: labelToSave } : b
                ),
            });

            if (previousAssignment?.kind === 'sequence' && previousAssignment.sequenceId !== pendingAssignment.sequenceId) {
                configuratorStore.deleteAnonymousSequence(previousAssignment.sequenceId);
            }
        }

        onSaveComplete();
    }
</script>

{#snippet labelInput()}
    <label class="label">
        <span class="label-text text-xs uppercase tracking-wider">Label</span>
        <input class="input" bind:value={pendingLabel} />
    </label>
{/snippet}

<ButtonAssignmentEditor
    currentAssignment={committedAssignment}
    resetKey={String(button.id)}
    header={labelInput}
    onSave={handleSave}
    onCancel={onCancel}
/>
