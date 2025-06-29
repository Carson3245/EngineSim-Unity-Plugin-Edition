using UnityEngine;

public class CameraMoveButton : MonoBehaviour
{
    [Tooltip("Alvo para onde a cmera deve ir")]
    public Transform targetPosition;
    [Tooltip("Velocidade de transio")]
    public float speed = 2f;

    #region Button Callback
    // Este mtodo aparece no OnClick() do boto
    public void MoveCamera()
    {
        if (MenuCameraController.Instance != null && targetPosition != null)
            MenuCameraController.Instance.MoveTo(targetPosition, speed);
    }
    #endregion

}
