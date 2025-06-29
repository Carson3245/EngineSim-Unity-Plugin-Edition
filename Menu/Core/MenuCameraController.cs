using System.Collections;
using UnityEngine;

public class MenuCameraController : MonoBehaviour
{
    public static MenuCameraController Instance;

    [Header("Camera Settings")]
    public float defaultSpeed = 2f;

    [Tooltip("Se no passar Transform ao chamar MoveToReturn, a cmera usar este alvo")]
    public Transform defaultReturnTarget;

    private Coroutine currentMoveRoutine;


    #region Unity Callbacks
    private void Awake()

    {
        if (Instance == null) Instance = this;
        else Destroy(gameObject);
    }

#endregion

    #region Movement

    // Move para qualquer Transform com velocidade
    public void MoveTo(Transform target, float speed)
    {
        if (currentMoveRoutine != null)
            StopCoroutine(currentMoveRoutine);
        currentMoveRoutine = StartCoroutine(MoveToRoutine(target.position, target.rotation, speed));
    }

    // Chamvel no OnClick: usa defaultSpeed
    public void MoveTo(Transform target)
    {
        MoveTo(target, defaultSpeed);
    }

    // Move para a posio/rotao armazenada, mantendo rotao atual
    public void MoveTo(Vector3 pos, Quaternion rot, float speed)
    {
        if (currentMoveRoutine != null)
            StopCoroutine(currentMoveRoutine);
        currentMoveRoutine = StartCoroutine(MoveToRoutine(pos, rot, speed));
    }

    // Move para defaultReturnTarget com defaultSpeed
    public void MoveToReturn()
    {
        if (defaultReturnTarget != null)
            MoveTo(defaultReturnTarget, defaultSpeed);
    }


    #endregion


    private IEnumerator MoveToRoutine(Vector3 targetPos, Quaternion targetRot, float speed)
    {
        Transform cam = transform;
        Vector3 startPos = cam.position;
        Quaternion startRot = cam.rotation;
        float t = 0f;

        while (t < 1f)
        {
            t += Time.deltaTime * speed;
            float s = Mathf.SmoothStep(0f, 1f, t);
            cam.position = Vector3.Lerp(startPos, targetPos, s);
            cam.rotation = Quaternion.Slerp(startRot, targetRot, s);
            yield return null;
        }
        cam.position = targetPos;
        cam.rotation = targetRot;
        currentMoveRoutine = null;
    }



}
