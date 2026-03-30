function toggle(value) 
{
  const urlInput = document.getElementById("url");
  const fileInput = document.getElementById("file");

  if (value === "chrome") 
  {
    urlInput.style.display = "block";
    fileInput.style.display = "none";
  } else 
  {
    urlInput.style.display = "none";
    fileInput.style.display = "block";
  }
}

toggle(document.getElementById("destination").value);