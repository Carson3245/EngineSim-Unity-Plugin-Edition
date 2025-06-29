using UnityEngine;
using UnityEngine.InputSystem;

public class MenuStarterInput : MonoBehaviour
{
    [SerializeField] private MenuNavigator navigator;
    [SerializeField] private int targetPanelIndex = 1;
    private bool hasStarted = false;

    #region Unity Callbacks
    private void Update()
    {
        if (!hasStarted && Keyboard.current.anyKey.wasPressedThisFrame)
        {
            hasStarted = true;
            navigator.GoToPanel(targetPanelIndex);
        }
    }

    #endregion

}
