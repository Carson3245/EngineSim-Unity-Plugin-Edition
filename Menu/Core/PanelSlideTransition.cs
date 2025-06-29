using System.Collections;
using UnityEngine;
using TMPro;
using UnityEngine.InputSystem;


// Renamed to match file name for Unity script reference
public class PanelSlideTransition : MonoBehaviour

{
    [SerializeField] private RectTransform currentPanel;
    [SerializeField] private RectTransform nextPanel;
    [SerializeField] private float transitionDuration = 1f;
    [SerializeField] private SlideDirection slideOutDirection = SlideDirection.Left;
    [SerializeField] private SlideDirection slideInDirection = SlideDirection.Right;
    [SerializeField] private AudioSource audioSource;
    [SerializeField] private AudioClip beepClip;
    [Header("Optional Typing Effect")]
    [SerializeField] private TMP_Text[] textsToType;
    [SerializeField] private string[] fullTexts;
    [SerializeField] private float typingDelay = 0.05f;

    private bool hasStarted = false;

    public enum SlideDirection { Left, Right, Up, Down }


    #region Unity Callbacks
    private void Start()

    {
        if (nextPanel != null)
            nextPanel.gameObject.SetActive(false);
    }


    private void Update()

    {
        if (!hasStarted && Keyboard.current != null && Keyboard.current.anyKey.wasPressedThisFrame)
        {
            hasStarted = true;
            StartSlideTransition();
        }
    }

    #endregion


    public void StartSlideTransition()
    {
        StartCoroutine(SlidePanels());
    }


    #region Slide Logic

    private IEnumerator SlidePanels()
    {
        if (audioSource != null && beepClip != null)
            audioSource.PlayOneShot(beepClip);

        nextPanel.gameObject.SetActive(true);

        Vector2 screen = new Vector2(Screen.width, Screen.height);
        Vector2 startA = Vector2.zero;
        Vector2 endA = GetOffset(startA, slideOutDirection, screen);
        Vector2 endB = Vector2.zero;
        Vector2 startB = GetOffset(endB, slideInDirection, screen);

        currentPanel.anchoredPosition = startA;
        nextPanel.anchoredPosition = startB;

        float t = 0f;
        while (t < 1f)
        {
            t += Time.deltaTime / transitionDuration;
            float s = Mathf.SmoothStep(0f, 1f, t);
            currentPanel.anchoredPosition = Vector2.Lerp(startA, endA, s);
            nextPanel.anchoredPosition = Vector2.Lerp(startB, endB, s);
            yield return null;
        }

        currentPanel.gameObject.SetActive(false);
        currentPanel.anchoredPosition = endA;
        nextPanel.anchoredPosition = endB;

        // Typing effect
        if (textsToType.Length == fullTexts.Length)
        {
            for (int i = 0; i < textsToType.Length; i++)
                StartCoroutine(TypeText(textsToType[i], fullTexts[i], typingDelay));
        }
    }

    private Vector2 GetOffset(Vector2 origin, SlideDirection dir, Vector2 size)
    {

        switch (dir)
        {
            case SlideDirection.Left: return origin + Vector2.left * size.x;
            case SlideDirection.Right: return origin + Vector2.right * size.x;
            case SlideDirection.Up: return origin + Vector2.up * size.y;
            case SlideDirection.Down: return origin + Vector2.down * size.y;
            default: return origin;
        }

    }

    private IEnumerator TypeText(TMP_Text textComponent, string fullText, float delay)
    {
        textComponent.text = string.Empty;
        foreach (char c in fullText)
        {
            textComponent.text += c;
            if (audioSource != null && beepClip != null)
                audioSource.PlayOneShot(beepClip, 0.1f);
            yield return new WaitForSeconds(delay);
        }
    }

    #endregion
}
