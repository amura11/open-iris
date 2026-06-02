<script lang="ts">
    import type { ButtonDescriptor } from '@layout/layout-types.ts';
    import type { PendingButtonAssignment } from '@model/configurator-types.ts';
    import { configuratorStore } from '@stores/configurator-store.svelte.ts';
    import { resolveAssignmentDisplay } from '@utils/assignment-display.ts';
    import ButtonCard from './ButtonCard.svelte';
    import ButtonAssignmentEditor from './ButtonAssignmentEditor.svelte';

    interface Props {
        button:      ButtonDescriptor;
        onEnterEdit: () => void;
        onExitEdit:  () => void;
    }

    let { button, onEnterEdit, onExitEdit }: Props = $props();

    let buttonConfig = $derived(
        configuratorStore.selectedState.physicalButtons.find(b => b.buttonCode === button.buttonCode) ?? null
    );

    let committedAssignment = $derived(buttonConfig?.assignment ?? null);

    let display = $derived(
        resolveAssignmentDisplay(
            committedAssignment,
            configuratorStore.sequences,
            configuratorStore.devices,
            configuratorStore.states
        )
    );

    let inspectorMode = $state<'view' | 'edit'>('view');
    let editorKey     = $state(0);

    $effect(() => {
        button.buttonCode; // reset when the selected button changes
        inspectorMode = 'view';
        editorKey     = 0;
    });

    function handleEnterEdit() {
        inspectorMode = 'edit';
        onEnterEdit();
    }

    function handleSave(pendingAssignment: PendingButtonAssignment | null) {
        if (pendingAssignment !== null) {
            if (pendingAssignment.kind === 'single_action') {
                configuratorStore.assignPhysicalButtonAction(button.buttonCode, pendingAssignment.step);
            } else if (pendingAssignment.kind === 'anonymous_sequence') {
                configuratorStore.assignPhysicalButtonAnonymousSequence(button.buttonCode, pendingAssignment.steps, pendingAssignment.name, pendingAssignment.delayMs);
            } else if (pendingAssignment.kind === 'named_sequence') {
                configuratorStore.assignPhysicalButtonNamedSequence(button.buttonCode, pendingAssignment.sequenceId);
            }
        }

        inspectorMode = 'view';
        onExitEdit();
    }

    function handleCancel() {
        editorKey++;
        inspectorMode = 'view';
        onExitEdit();
    }
</script>

<div class="flex flex-col gap-4 flex-1 min-h-0">
    {#if inspectorMode === 'view'}
        <ButtonCard
            title={display.title}
            subtitle={display.subtitle}
            kind={display.kind}
            states={configuratorStore.states}
            steps={display.steps}
            onEdit={handleEnterEdit}
            onClear={committedAssignment ? () => configuratorStore.removePhysicalButtonAssignment(button.buttonCode) : undefined}
        />
    {:else}
        <ButtonAssignmentEditor
            currentAssignment={committedAssignment}
            resetKey={`${button.buttonCode}-${editorKey}`}
            onSave={handleSave}
            onCancel={handleCancel}
        />
    {/if}
</div>
