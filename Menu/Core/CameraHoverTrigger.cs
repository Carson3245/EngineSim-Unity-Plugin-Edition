using System.Collections;
using UnityEngine;
using UnityEngine.EventSystems;

public class CameraHoverTrigger : MonoBehaviour,
    IPointerEnterHandler, IPointerExitHandler, IPointerClickHandler
{
    [Header("Hover Settings")]
    public Transform cameraTargetPosition;
    public float transitionSpeed = 2f;
    public float returnDelay = 0.5f;

    private bool hasClicked = false;
    private Coroutine returnRoutine;
    private static CameraHoverTrigger activeHover;


    #region Pointer Events

    public void OnPointerEnter(PointerEventData eventData)
    {
        if (hasClicked || MenuCameraController.Instance == null || cameraTargetPosition == null)
            return;

        // Cancela retorno agendado de outro trigger, se houver
        if (activeHover != null && activeHover != this)
            activeHover.CancelReturn();

        activeHover = this;

        // Cancela retorno desta instncia
        CancelReturn();

        // Move para o hover target
        MenuCameraController.Instance.MoveTo(cameraTargetPosition, transitionSpeed);
    }

    public void OnPointerExit(PointerEventData eventData)
    {
        if (hasClicked || MenuCameraController.Instance == null)
            return;

        // Agenda voltar ao MainMenuCam aps delay
        returnRoutine = StartCoroutine(DelayedReturn());
    }

    public void OnPointerClick(PointerEventData eventData)
    {
        // Bloqueia qualquer retorno futuro
        hasClicked = true;
        CancelReturn();
        if (activeHover == this) activeHover = null;
    }

    private IEnumerator DelayedReturn()
    {
        yield return new WaitForSeconds(returnDelay);

        if (activeHover == this && !hasClicked)
        {
            MenuCameraController.Instance.MoveToReturn();
            activeHover = null;
        }

        returnRoutine = null;
    }

    private void CancelReturn()
    {
        if (returnRoutine != null)
        {
            StopCoroutine(returnRoutine);
            returnRoutine = null;
        }
    }

    #endregion
}
