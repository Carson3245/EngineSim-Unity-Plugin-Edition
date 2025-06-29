using UnityEngine;
using UnityEngine.EventSystems;
using TMPro;

[RequireComponent(typeof(CanvasGroup))]
public class MenuGlitchEffect : MonoBehaviour, IPointerEnterHandler, IPointerExitHandler
{
    [Header("Glitch Settings")]
    [Tooltip("Ativa/desativa todo o efeito de glitch neste boto")]
    [SerializeField] private bool enableGlitch = true;

    [SerializeField] private RectTransform targetTransform;
    [SerializeField] private TMP_Text targetText;
    [Header("SFX Settings")]
    [Tooltip("Fonte de udio para tocar o SFX de hover")]
    [SerializeField] private AudioSource SFX;
    [SerializeField] private AudioClip hoverClip;

    [SerializeField] private float pulseScale = 1.05f;
    [SerializeField] private float speed = 5f;
    [SerializeField] private float glitchStrength = 1.5f;
    [SerializeField] private Color flashColor = Color.red;
    [SerializeField] private float flashSpeed = 5f;
    [SerializeField] private float alphaFlashMin = 0.7f;
    [SerializeField] private float alphaFlashMax = 1.0f;

    private Vector3 originalScale;
    private Vector3 originalPosition;
    private Color originalColor;
    private CanvasGroup canvasGroup;
    private bool isHovered = false;


    #region Unity Callbacks

    private void Start()
    {
        if (targetTransform == null)
            targetTransform = GetComponent<RectTransform>();
        if (targetText == null)
            targetText = GetComponentInChildren<TMP_Text>();
        canvasGroup = GetComponent<CanvasGroup>();

        originalScale = targetTransform.localScale;
        originalPosition = targetTransform.localPosition;
        originalColor = targetText.color;
    }

    private void Update()
    {
        if (!enableGlitch || !isHovered)
            return;

        // pulso de escala
        float factor = Mathf.Lerp(1f, pulseScale, Mathf.PingPong(Time.time * speed, 1f));
        targetTransform.localScale = originalScale * factor;

        // deslocamento aleatrio
        float offsetX = Random.Range(-glitchStrength, glitchStrength);
        targetTransform.localPosition = originalPosition + new Vector3(offsetX, 0f, 0f);

        // piscar a cor e alpha
        float lerp = Mathf.PingPong(Time.time * flashSpeed, 1f);
        targetText.color = Color.Lerp(originalColor, flashColor, lerp);
        canvasGroup.alpha = Mathf.Lerp(alphaFlashMin, alphaFlashMax, lerp);
    }

    #endregion

    #region Pointer Events

    public void OnPointerEnter(PointerEventData eventData)
    {
        if (!enableGlitch)
            return;

        isHovered = true;
        if (SFX != null && hoverClip != null)
            SFX.PlayOneShot(hoverClip);
    }

    public void OnPointerExit(PointerEventData eventData)
    {
        if (!enableGlitch)
            return;

        isHovered = false;
        targetTransform.localScale = originalScale;
        targetTransform.localPosition = originalPosition;
        targetText.color = originalColor;
        canvasGroup.alpha = 1f;
    }

    #endregion

}
