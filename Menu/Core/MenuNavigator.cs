using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using TMPro;
using UnityEngine.InputSystem;

public class MenuNavigator : MonoBehaviour
{
    [Header("Panels")]
    [SerializeField] private PanelData[] panels;
    [SerializeField] private float transitionDuration = 1f;

    [Header("Terminal Typing")]
    [SerializeField] private AudioSource audioSource;
    [Tooltip("Som de cada tecla pressionada")]
    [SerializeField] private AudioClip keyPressClip;
    [Tooltip("Som de concluso ao terminar todas as linhas")]
    [SerializeField] private AudioClip finishClip;
    [SerializeField] private float typingDelay = 0.05f;

    private int currentIndex = 0;
    private bool inTransition = false;
    private Stack<int> history = new Stack<int>();


    #region Unity Callbacks
    private void Start()

    {
        for (int i = 1; i < panels.Length; i++)
            panels[i]?.panel.gameObject.SetActive(false);
    }


    private void Update()

    {
        if (Keyboard.current != null && Keyboard.current.escapeKey.wasPressedThisFrame && history.Count > 0)
            GoToPanel(history.Pop(), remember: false);
    }

    #endregion

    #region Navigation

    public void GoToPanel(int newIndex, bool remember = true)
    {
        if (inTransition || newIndex == currentIndex || newIndex < 0 || newIndex >= panels.Length)
            return;

        if (remember) history.Push(currentIndex);
        StartCoroutine(SlideToPanel(currentIndex, newIndex));
        currentIndex = newIndex;
    }

    public void GoToPanelPublic(int index)
    {
        GoToPanel(index);
    }

    private IEnumerator SlideToPanel(int fromIdx, int toIdx)
    {
        inTransition = true;
        var fromRT = panels[fromIdx].panel;
        var toRT = panels[toIdx].panel;

        Vector2 screen = new Vector2(Screen.width, Screen.height);
        Vector2 startA = Vector2.zero;
        Vector2 endA = MenuNavigatorExtensions.GetOffset(startA, panels[fromIdx].slideOutDirection, screen);
        Vector2 startB = MenuNavigatorExtensions.GetOffset(Vector2.zero, panels[toIdx].slideInDirection, screen);

        fromRT.anchoredPosition = startA;
        toRT.anchoredPosition = startB;
        toRT.gameObject.SetActive(true);

        float t = 0f;
        while (t < 1f)
        {
            t += Time.deltaTime / transitionDuration;
            float s = Mathf.SmoothStep(0f, 1f, t);
            fromRT.anchoredPosition = Vector2.Lerp(startA, endA, s);
            toRT.anchoredPosition = Vector2.Lerp(startB, Vector2.zero, s);
            yield return null;
        }

        fromRT.gameObject.SetActive(false);
        toRT.anchoredPosition = Vector2.zero;

        // Agora, chamo um nico coroutine que digita LINHA a LINHA e s no final toca o finishClip
        yield return StartCoroutine(TypeAllLinesThenBeep(panels[toIdx]));

        inTransition = false;
    }

    private IEnumerator TypeAllLinesThenBeep(PanelData data)
    {
        // digita cada linha, uma aps a outra
        for (int i = 0; i < data.textsToType.Length && i < data.fullTexts.Length; i++)
        {
            yield return StartCoroutine(TypeOneLine(data.textsToType[i], data.fullTexts[i]));
        }
        // s no final, toca o som de concluso
        if (audioSource != null && finishClip != null)
            audioSource.PlayOneShot(finishClip, 0.75f);
    }

    private IEnumerator TypeOneLine(TMP_Text textComp, string fullText)
    {
        textComp.text = "";
        foreach (char c in fullText)
        {
            textComp.text += c;
            if (audioSource != null && keyPressClip != null)
                audioSource.PlayOneShot(keyPressClip, 0.1f);
            yield return new WaitForSeconds(typingDelay);
        }
    }

    #endregion

}
