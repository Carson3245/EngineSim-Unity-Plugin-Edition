using UnityEngine;
using UnityEngine.InputSystem;

public class MenuInputHandler : MonoBehaviour
{
    private GameInputActions input;

    [SerializeField] private MenuCameraController cameraController;
    [SerializeField] private Transform mainMenuPosition;
    [SerializeField] private float transitionSpeed = 5f; // Adicionei este campo


    #region Unity Callbacks

    private void Awake()
    {
        input = new GameInputActions();
    }

    private void OnEnable()
    {
        input.UI.Enable();
        input.UI.Cancel.performed += OnCancel;
    }

    private void OnDisable()
    {
        input.UI.Cancel.performed -= OnCancel;
        input.UI.Disable();
    }

    #endregion

    #region Input Handling

    private void OnCancel(InputAction.CallbackContext context)
    {
        cameraController.MoveTo(mainMenuPosition, transitionSpeed);
    }

    #endregion

}
