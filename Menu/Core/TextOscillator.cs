using System.Collections;
using UnityEngine;
using TMPro;
using UnityEngine.EventSystems;

[DisallowMultipleComponent]
public class TextOscillator : MonoBehaviour, IPointerEnterHandler
{
    [Header("Menu Options (in display order)")]
    [SerializeField] private TMP_Text[] optionTexts;
    [Tooltip("Intervalo (segundos) entre piscares do cursor")]
    [SerializeField] private float blinkInterval = 0.5f;

    private string[] baseTexts;
    private int selectedIndex = 0;
    private bool cursorVisible = true;
    private Coroutine blinkRoutine;


    #region Unity Callbacks
    private void Awake()

    {
        // Salva o texto original de cada opo
        baseTexts = new string[optionTexts.Length];
        for (int i = 0; i < optionTexts.Length; i++)
            baseTexts[i] = optionTexts[i].text;
    }


    private void OnEnable()

    {
        // Inicia piscador
        blinkRoutine = StartCoroutine(BlinkCursor());
        UpdateDisplay();
    }


    private void OnDisable()

    {
        if (blinkRoutine != null)
            StopCoroutine(blinkRoutine);
    }

    #endregion

    #region Input

    /// <summary>
    /// Chamado pelo Event Trigger (Pointer Enter) de cada opo.
    /// </summary>
    public void OnPointerEnter(PointerEventData eventData)
    {
        // Descobre qual Text recebeu o hover
        var hovered = eventData.pointerEnter.GetComponent<TMP_Text>();
        if (hovered == null) return;

        // Busca ndice daquela opo
        for (int i = 0; i < optionTexts.Length; i++)
        {
            if (optionTexts[i] == hovered)
            {
                selectedIndex = i;
                cursorVisible = true; // sempre visvel ao mudar
                UpdateDisplay();
                break;
            }
        }
    }

    #endregion

    #region Cursor Logic

    private IEnumerator BlinkCursor()
    {
        while (true)
        {
            yield return new WaitForSeconds(blinkInterval);
            cursorVisible = !cursorVisible;
            UpdateDisplay();
        }
    }

    /// <summary>
    /// Reconstroi todo o menu: 
    ///   - prefixa >  na linha selecionada e    nas outras  
    ///   - adiciona _ ao fim da linha selecionada quando cursorVisible == true  
    /// </summary>
    private void UpdateDisplay()
    {
        for (int i = 0; i < optionTexts.Length; i++)
        {
            string prefix = (i == selectedIndex) ? "> " : "  ";
            string txt = baseTexts[i];
            if (i == selectedIndex && cursorVisible)
                txt += "_";
            optionTexts[i].text = prefix + txt;
        }
    }

    #endregion

}
